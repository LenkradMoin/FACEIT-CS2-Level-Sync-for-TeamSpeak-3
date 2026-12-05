#include <atomic>
#include <chrono>
#include <cstdio>
#include <cstring>
#include <fstream>
#include <map>
#include <mutex>
#include <set>
#include <sstream>
#include <string>
#include <thread>
#include <vector>
#include <windows.h>
#include <winhttp.h>

#include "json.hpp"
#include "plugin.h"
#include "teamspeak/public_definitions.h"
#include "teamspeak/public_errors.h"
#include "teamspeak/public_rare_definitions.h"
#include "ts3_functions.h"

static struct TS3Functions ts3Functions;
static char*               pluginID          = nullptr;
static int                 currentLevel      = 0;
static int                 currentElo        = 0;
static std::string         currentFaceitName = "";
static std::string         currentPlayerUrl  = "";
static std::string         savedNickname     = "";

static std::mutex                              stateMutex;
static std::map<uint64, std::map<int, uint64>> serverFaceitGroups;
static std::set<uint64>                        connectedServers;
static std::atomic<bool>                       keepRunning{false};
static std::thread                             refreshThread;

enum { MENU_ID_SETTINGS = 1, MENU_ID_REFRESH = 2 };

std::string getIniPath()
{
    char pluginPath[512];
    ts3Functions.getPluginPath(pluginPath, sizeof(pluginPath), "");
    return std::string(pluginPath) + "faceit_status.ini";
}

void loadNickname()
{
    std::ifstream file(getIniPath());
    if (!file.is_open())
        return;
    std::string line;
    while (std::getline(file, line)) {
        if (line.rfind("nickname=", 0) == 0) {
            savedNickname = line.substr(9);
            while (!savedNickname.empty() && (savedNickname.back() == '\r' || savedNickname.back() == '\n' || savedNickname.back() == ' ')) {
                savedNickname.pop_back();
            }
        }
    }
}

void saveNickname(const std::string& nick)
{
    savedNickname = nick;
    std::ofstream file(getIniPath(), std::ios::trunc);
    if (file.is_open()) {
        file << "nickname=" << savedNickname << "\n";
    }
}

std::string resolveEffectiveNickname(uint64 scHandlerID)
{
    if (!savedNickname.empty())
        return savedNickname;
    anyID myID = 0;
    if (scHandlerID != 0 && ts3Functions.getClientID(scHandlerID, &myID) == ERROR_ok) {
        char* tsName = nullptr;
        if (ts3Functions.getClientVariableAsString(scHandlerID, myID, CLIENT_NICKNAME, &tsName) == ERROR_ok && tsName) {
            std::string res(tsName);
            ts3Functions.freeMemory(tsName);
            return res;
        }
    }
    return "";
}

void applyServerGroupForLevel(uint64 scHandlerID, int level)
{
    if (scHandlerID == 0 || level < 1 || level > 10)
        return;

    std::map<int, uint64> levelMap;
    {
        std::lock_guard<std::mutex> lock(stateMutex);
        auto                        it = serverFaceitGroups.find(scHandlerID);
        if (it == serverFaceitGroups.end() || it->second.empty())
            return;
        levelMap = it->second;
    }

    auto targetIt = levelMap.find(level);
    if (targetIt == levelMap.end())
        return;
    uint64 targetGroupID = targetIt->second;

    anyID myID = 0;
    if (ts3Functions.getClientID(scHandlerID, &myID) != ERROR_ok)
        return;

    uint64 myDbID = 0;
    if (ts3Functions.getClientVariableAsUInt64(scHandlerID, myID, CLIENT_DATABASE_ID, &myDbID) != ERROR_ok || myDbID == 0)
        return;

    std::vector<uint64> activeGroups;
    char*               groupsStr = nullptr;
    if (ts3Functions.getClientVariableAsString(scHandlerID, myID, CLIENT_SERVERGROUPS, &groupsStr) == ERROR_ok && groupsStr) {
        std::stringstream ss(groupsStr);
        std::string       token;
        while (std::getline(ss, token, ',')) {
            if (!token.empty()) {
                activeGroups.push_back(std::strtoull(token.c_str(), nullptr, 10));
            }
        }
        ts3Functions.freeMemory(groupsStr);
    }

    bool alreadyHasTarget = false;
    for (uint64 gid : activeGroups) {
        if (gid == targetGroupID) {
            alreadyHasTarget = true;
            continue;
        }
        for (const auto& pair : levelMap) {
            if (pair.second == gid) {
                ts3Functions.requestServerGroupDelClient(scHandlerID, gid, myDbID, nullptr);
                break;
            }
        }
    }

    if (!alreadyHasTarget) {
        ts3Functions.requestServerGroupAddClient(scHandlerID, targetGroupID, myDbID, nullptr);
    }
}

void fetchAndApplyFaceitData(uint64 scHandlerID, bool notifyInChat)
{
    if (scHandlerID == 0) {
        scHandlerID = ts3Functions.getCurrentServerConnectionHandlerID();
    }
    if (scHandlerID == 0)
        return;

    anyID myID = 0;
    if (ts3Functions.getClientID(scHandlerID, &myID) != ERROR_ok)
        return;

    std::string nickname = resolveEffectiveNickname(scHandlerID);
    if (nickname.empty())
        return;

    HINTERNET hSession = WinHttpOpen(L"TS3-Faceit-Status/1.3", WINHTTP_ACCESS_TYPE_DEFAULT_PROXY, NULL, NULL, 0);
    if (!hSession)
        return;

    HINTERNET hConnect = WinHttpConnect(hSession, L"himstedt-digital.com", INTERNET_DEFAULT_HTTPS_PORT, 0);
    if (!hConnect) {
        WinHttpCloseHandle(hSession);
        return;
    }

    std::wstring wNick(nickname.begin(), nickname.end());
    std::wstring path = L"/api/faceit?nickname=" + wNick;

    HINTERNET hRequest = WinHttpOpenRequest(hConnect, L"GET", path.c_str(), NULL, WINHTTP_NO_REFERER, WINHTTP_DEFAULT_ACCEPT_TYPES, WINHTTP_FLAG_SECURE);
    if (hRequest) {
        if (WinHttpSendRequest(hRequest, WINHTTP_NO_ADDITIONAL_HEADERS, 0, WINHTTP_NO_REQUEST_DATA, 0, 0, 0) && WinHttpReceiveResponse(hRequest, NULL)) {

            DWORD statusCode = 0, statusSize = sizeof(statusCode);
            WinHttpQueryHeaders(hRequest, WINHTTP_QUERY_STATUS_CODE | WINHTTP_QUERY_FLAG_NUMBER, WINHTTP_HEADER_NAME_BY_INDEX, &statusCode, &statusSize, WINHTTP_NO_HEADER_INDEX);

            DWORD       dwSize = 0;
            std::string responseBody;
            do {
                WinHttpQueryDataAvailable(hRequest, &dwSize);
                if (!dwSize)
                    break;
                std::string buffer(dwSize, 0);
                DWORD       dwDownloaded = 0;
                WinHttpReadData(hRequest, &buffer[0], dwSize, &dwDownloaded);
                responseBody.append(buffer.data(), dwDownloaded);
            } while (dwSize > 0);

            if (statusCode == 200) {
                auto json = nlohmann::json::parse(responseBody, nullptr, false);
                if (!json.is_discarded()) {
                    int newLevel = json.value("level", 0);
                    int newElo   = json.value("elo", 0);

                    if (newLevel > 0) {
                        currentFaceitName = json.value("nickname", nickname);
                        currentLevel      = newLevel;
                        currentElo        = newElo;
                        currentPlayerUrl  = json.value("url", "");

                        {
                            std::lock_guard<std::mutex> lock(stateMutex);
                            serverFaceitGroups[scHandlerID].clear();
                        }
                        ts3Functions.requestServerGroupList(scHandlerID, nullptr);

                        if (notifyInChat) {
                            std::string msg = "[FACEIT] " + currentFaceitName + " -> Level " + std::to_string(currentLevel) + " (" + std::to_string(currentElo) + " ELO)";
                            ts3Functions.printMessageToCurrentTab(msg.c_str());
                        }
                    }
                }
            } else if (notifyInChat) {
                ts3Functions.printMessageToCurrentTab(("[FACEIT] Player '" + nickname + "' not found (HTTP " + std::to_string(statusCode) + ").").c_str());
            }
        }
        WinHttpCloseHandle(hRequest);
    }
    WinHttpCloseHandle(hConnect);
    WinHttpCloseHandle(hSession);
}

// --- Natives Windows-Einstellungsfenster ---
#define IDC_EDIT_NICK 101
#define IDC_BTN_SAVE 102

LRESULT CALLBACK SettingsWndProc(HWND hwnd, UINT msg, WPARAM wParam, LPARAM lParam)
{
    static HWND hEdit = nullptr;
    switch (msg) {
        case WM_CREATE: {
            HFONT hFont = (HFONT)GetStockObject(DEFAULT_GUI_FONT);

            HWND hLabel = CreateWindowA("STATIC", "FACEIT Nickname (leave empty to use TS3 name):", WS_VISIBLE | WS_CHILD, 16, 16, 295, 20, hwnd, NULL, NULL, NULL);
            SendMessage(hLabel, WM_SETFONT, (WPARAM)hFont, TRUE);

            hEdit = CreateWindowExA(WS_EX_CLIENTEDGE, "EDIT", savedNickname.c_str(), WS_VISIBLE | WS_CHILD | ES_AUTOHSCROLL, 16, 40, 295, 24, hwnd, (HMENU)IDC_EDIT_NICK, NULL, NULL);
            SendMessage(hEdit, WM_SETFONT, (WPARAM)hFont, TRUE);

            HWND hBtn = CreateWindowA("BUTTON", "Save & Sync Now", WS_VISIBLE | WS_CHILD | BS_DEFPUSHBUTTON, 16, 76, 295, 28, hwnd, (HMENU)IDC_BTN_SAVE, NULL, NULL);
            SendMessage(hBtn, WM_SETFONT, (WPARAM)hFont, TRUE);
            break;
        }
        case WM_COMMAND:
            if (LOWORD(wParam) == IDC_BTN_SAVE) {
                char buf[128] = {0};
                GetWindowTextA(hEdit, buf, sizeof(buf));
                saveNickname(buf);
                std::thread([]() { fetchAndApplyFaceitData(0, true); }).detach();
                DestroyWindow(hwnd);
            }
            break;
        case WM_CLOSE:
            DestroyWindow(hwnd);
            break;
        case WM_DESTROY:
            PostQuitMessage(0);
            break;
        default:
            return DefWindowProcA(hwnd, msg, wParam, lParam);
    }
    return 0;
}

void openSettingsWindow()
{
    std::thread([]() {
        WNDCLASSA wc     = {0};
        wc.lpfnWndProc   = SettingsWndProc;
        wc.hInstance     = GetModuleHandleA(NULL);
        wc.hbrBackground = (HBRUSH)(COLOR_WINDOW + 1);
        wc.lpszClassName = "FaceitStatusSettingsWnd";
        RegisterClassA(&wc);

        int  scrW = GetSystemMetrics(SM_CXSCREEN);
        int  scrH = GetSystemMetrics(SM_CYSCREEN);
        HWND hwnd = CreateWindowExA(WS_EX_TOPMOST, "FaceitStatusSettingsWnd", "FACEIT Status - Settings", WS_OVERLAPPED | WS_CAPTION | WS_SYSMENU, (scrW - 340) / 2, (scrH - 155) / 2, 340, 155, NULL, NULL, wc.hInstance, NULL);

        ShowWindow(hwnd, SW_SHOW);
        UpdateWindow(hwnd);

        MSG msg;
        while (GetMessageA(&msg, NULL, 0, 0)) {
            TranslateMessage(&msg);
            DispatchMessageA(&msg);
        }
    }).detach();
}

// --- Pflicht-Exports für TeamSpeak 3 ---
const char* ts3plugin_name()
{ return "FACEIT Level & ELO Status"; }
const char* ts3plugin_version()
{ return "1.3.0"; }
int ts3plugin_apiVersion()
{ return 26; }
const char* ts3plugin_author()
{ return "LKRD"; }
const char* ts3plugin_description()
{ return "Automatically syncs your CS2 FACEIT Skill Level (1-10) with TeamSpeak 3 server groups."; }

void ts3plugin_setFunctionPointers(const struct TS3Functions funcs)
{ ts3Functions = funcs; }

void ts3plugin_registerPluginID(const char* id)
{
    size_t sz = std::strlen(id) + 1;
    pluginID  = (char*)malloc(sz);
    if (pluginID)
        std::memcpy(pluginID, id, sz);
}

int ts3plugin_init()
{
    loadNickname();
    keepRunning = true;

    // Hintergrund-Loop: Aktualisiert verbundene Server alle 5 Minuten (300 Sek.)
    refreshThread = std::thread([]() {
        int elapsedSec = 0;
        while (keepRunning) {
            std::this_thread::sleep_for(std::chrono::seconds(1));
            if (!keepRunning)
                break;
            if (++elapsedSec >= 300) {
                elapsedSec = 0;
                std::vector<uint64> targets;
                {
                    std::lock_guard<std::mutex> lock(stateMutex);
                    targets.assign(connectedServers.begin(), connectedServers.end());
                }
                for (uint64 scID : targets) {
                    fetchAndApplyFaceitData(scID, false);
                }
            }
        }
    });

    return 0;
}

void ts3plugin_shutdown()
{
    keepRunning = false;
    if (refreshThread.joinable()) {
        refreshThread.join();
    }
    if (pluginID) {
        free(pluginID);
        pluginID = nullptr;
    }
}

static struct PluginMenuItem* createMenuItem(enum PluginMenuType type, int id, const char* text, const char* icon)
{
    auto* item = (struct PluginMenuItem*)malloc(sizeof(struct PluginMenuItem));
    item->type = type;
    item->id   = id;
    std::strncpy(item->text, text, PLUGIN_MENU_BUFSZ - 1);
    item->text[PLUGIN_MENU_BUFSZ - 1] = '\0';
    std::strncpy(item->icon, icon, PLUGIN_MENU_BUFSZ - 1);
    item->icon[PLUGIN_MENU_BUFSZ - 1] = '\0';
    return item;
}

void ts3plugin_initMenus(struct PluginMenuItem*** menuItems, char** menuIcon)
{
    *menuItems      = (struct PluginMenuItem**)malloc(sizeof(struct PluginMenuItem*) * 3);
    (*menuItems)[0] = createMenuItem(PLUGIN_MENU_TYPE_GLOBAL, MENU_ID_SETTINGS, "Settings (FACEIT Nickname)", "icon.png");
    (*menuItems)[1] = createMenuItem(PLUGIN_MENU_TYPE_GLOBAL, MENU_ID_REFRESH, "Refresh Now", "icon.png");
    (*menuItems)[2] = nullptr;

    *menuIcon = (char*)malloc(9);
    std::strcpy(*menuIcon, "icon.png");
}

void ts3plugin_onMenuItemEvent(uint64 serverConnectionHandlerID, enum PluginMenuType type, int menuItemID, uint64 selectedItemID)
{
    if (menuItemID == MENU_ID_SETTINGS) {
        openSettingsWindow();
    } else if (menuItemID == MENU_ID_REFRESH) {
        std::thread([serverConnectionHandlerID]() { fetchAndApplyFaceitData(serverConnectionHandlerID, true); }).detach();
    }
}

void ts3plugin_onConnectStatusChangeEvent(uint64 serverConnectionHandlerID, int newStatus, unsigned int errorNumber)
{
    if (newStatus == STATUS_CONNECTION_ESTABLISHED) {
        {
            std::lock_guard<std::mutex> lock(stateMutex);
            connectedServers.insert(serverConnectionHandlerID);
        }
        std::thread([serverConnectionHandlerID]() {
            std::this_thread::sleep_for(std::chrono::milliseconds(1500));
            fetchAndApplyFaceitData(serverConnectionHandlerID, false);
        }).detach();
    } else if (newStatus == STATUS_DISCONNECTED) {
        std::lock_guard<std::mutex> lock(stateMutex);
        connectedServers.erase(serverConnectionHandlerID);
        serverFaceitGroups.erase(serverConnectionHandlerID);
    }
}

void ts3plugin_onServerGroupListEvent(uint64 serverConnectionHandlerID, uint64 serverGroupID, const char* name, int type, int iconID, int saveDB)
{
    if (type != 1 || !name)
        return;

    std::string       gName(name);
    const std::string prefix = "FACEIT Lvl ";
    if (gName.rfind(prefix, 0) == 0) {
        int lvl = std::atoi(gName.substr(prefix.size()).c_str());
        if (lvl >= 1 && lvl <= 10) {
            std::lock_guard<std::mutex> lock(stateMutex);
            serverFaceitGroups[serverConnectionHandlerID][lvl] = serverGroupID;
        }
    }
}

void ts3plugin_onServerGroupListFinishedEvent(uint64 serverConnectionHandlerID)
{
    if (currentLevel >= 1 && currentLevel <= 10) {
        applyServerGroupForLevel(serverConnectionHandlerID, currentLevel);
    }
}

void ts3plugin_infoData(uint64 serverConnectionHandlerID, uint64 id, enum PluginItemType type, char** data)
{
    if (type != PLUGIN_CLIENT || currentLevel == 0) {
        *data = nullptr;
        return;
    }

    anyID myID = 0;
    if (ts3Functions.getClientID(serverConnectionHandlerID, &myID) != ERROR_ok || (anyID)id != myID) {
        *data = nullptr;
        return;
    }

    std::string info = "\nFACEIT CS2: [B]" + currentFaceitName + "[/B] — Level [B]" + std::to_string(currentLevel) + "[/B] (" + std::to_string(currentElo) + " ELO)";
    if (!currentPlayerUrl.empty()) {
        info += " [[URL=" + currentPlayerUrl + "]Profile[/URL]]";
    }

    *data = (char*)malloc(info.size() + 1);
    if (*data) {
        std::memcpy(*data, info.c_str(), info.size() + 1);
    }
}

void ts3plugin_freeMemory(void* data)
{ free(data); }