/**
 * DinoBlockerPlugin - ASA Server Plugin
 * 
 * Automatically manages wild dino spawns based on player presence to reduce server load.
 * 
 * Features:
 * - Tracks player join/leave events
 * - Blocks wild dino spawns when server is empty
 * - Configurable countdown before activation
 * - RCON commands for server administration
 * - Wipes wild dinos as fallback option
 */

#include "API/ARK/Ark.h"
#include "json.hpp"
#include <fstream>
#include <chrono>
#include <atomic>

#pragma comment(lib, "AsaApi.lib")

// Plugin state
namespace DinoBlocker
{
    // Configuration
    struct Config
    {
        // General
        int EmptyServerDelaySeconds = 1800;     // 30 minutes default
        bool TestMode = false;
        int TestModeDelaySeconds = 10;
        std::string LogLevel = "info";

        // Spawn Control
        std::string Method = "block";           // block, pause, or wipe
        int WipeIntervalSeconds = 300;
        int CountdownWarningSeconds = 60;

        // Notifications
        bool EnableCountdown = true;
        bool EnableStatusMessages = true;
        std::vector<int> CountdownIntervals = { 60, 30, 10, 5, 4, 3, 2, 1 };

        // RCON
        bool EnableRCONCommands = true;
        std::string CommandPrefix = "dinoblocker";
    };

    // Runtime state
    struct State
    {
        std::atomic<int> PlayerCount{ 0 };
        std::atomic<bool> SpawnsBlocked{ false };
        std::atomic<bool> PluginEnabled{ true };
        std::atomic<bool> CountdownActive{ false };
        std::chrono::steady_clock::time_point LastPlayerLeftTime;
        std::chrono::steady_clock::time_point CountdownStartTime;
    };

    Config g_Config;
    State g_State;

    // Forward declarations
    void LoadConfig();
    void SaveConfig();
    int GetActiveDelay();
    void StartCountdown();
    void CancelCountdown();
    void BlockSpawns();
    void UnblockSpawns();
    void WipeWildDinos();
    void CheckCountdown();
    int GetPlayerCount();
    void RegisterCommands();
    void UnregisterCommands();
    void RegisterHooks();
    void UnregisterHooks();
}

// ============================================================================
// Configuration Management
// ============================================================================

void DinoBlocker::LoadConfig()
{
    const std::string configPath = AsaApi::Tools::GetCurrentDir() + "/ArkApi/Plugins/DinoBlockerPlugin/config.json";
    
    std::ifstream file(configPath);
    if (!file.is_open())
    {
        Log::GetLog()->warn("DinoBlocker: Config file not found, using defaults");
        SaveConfig();
        return;
    }

    try
    {
        nlohmann::json config;
        file >> config;
        file.close();

        // General settings
        if (config.contains("General"))
        {
            auto& general = config["General"];
            g_Config.EmptyServerDelaySeconds = general.value("EmptyServerDelaySeconds", 1800);
            g_Config.TestMode = general.value("TestMode", false);
            g_Config.TestModeDelaySeconds = general.value("TestModeDelaySeconds", 10);
            g_Config.LogLevel = general.value("LogLevel", "info");
        }

        // Spawn Control settings
        if (config.contains("SpawnControl"))
        {
            auto& spawn = config["SpawnControl"];
            g_Config.Method = spawn.value("Method", "block");
            g_Config.WipeIntervalSeconds = spawn.value("WipeIntervalSeconds", 300);
            g_Config.CountdownWarningSeconds = spawn.value("CountdownWarningSeconds", 60);
        }

        // Notification settings
        if (config.contains("Notifications"))
        {
            auto& notif = config["Notifications"];
            g_Config.EnableCountdown = notif.value("EnableCountdown", true);
            g_Config.EnableStatusMessages = notif.value("EnableStatusMessages", true);
            if (notif.contains("CountdownIntervals"))
            {
                g_Config.CountdownIntervals = notif["CountdownIntervals"].get<std::vector<int>>();
            }
        }

        // RCON settings
        if (config.contains("RCON"))
        {
            auto& rcon = config["RCON"];
            g_Config.EnableRCONCommands = rcon.value("EnableCommands", true);
            g_Config.CommandPrefix = rcon.value("CommandPrefix", "dinoblocker");
        }

        Log::GetLog()->info("DinoBlocker: Configuration loaded successfully");
        Log::GetLog()->info("DinoBlocker: Delay = {}s, TestMode = {}, Method = {}", 
            GetActiveDelay(), g_Config.TestMode ? "ON" : "OFF", g_Config.Method);
    }
    catch (const std::exception& e)
    {
        Log::GetLog()->error("DinoBlocker: Failed to parse config: {}", e.what());
    }
}

void DinoBlocker::SaveConfig()
{
    const std::string configPath = AsaApi::Tools::GetCurrentDir() + "/ArkApi/Plugins/DinoBlockerPlugin/config.json";

    nlohmann::json config;
    
    config["General"]["EmptyServerDelaySeconds"] = g_Config.EmptyServerDelaySeconds;
    config["General"]["TestMode"] = g_Config.TestMode;
    config["General"]["TestModeDelaySeconds"] = g_Config.TestModeDelaySeconds;
    config["General"]["LogLevel"] = g_Config.LogLevel;

    config["SpawnControl"]["Method"] = g_Config.Method;
    config["SpawnControl"]["WipeIntervalSeconds"] = g_Config.WipeIntervalSeconds;
    config["SpawnControl"]["CountdownWarningSeconds"] = g_Config.CountdownWarningSeconds;

    config["Notifications"]["EnableCountdown"] = g_Config.EnableCountdown;
    config["Notifications"]["EnableStatusMessages"] = g_Config.EnableStatusMessages;
    config["Notifications"]["CountdownIntervals"] = g_Config.CountdownIntervals;

    config["RCON"]["EnableCommands"] = g_Config.EnableRCONCommands;
    config["RCON"]["CommandPrefix"] = g_Config.CommandPrefix;

    std::ofstream file(configPath);
    if (file.is_open())
    {
        file << config.dump(4);
        file.close();
    }
}

int DinoBlocker::GetActiveDelay()
{
    return g_Config.TestMode ? g_Config.TestModeDelaySeconds : g_Config.EmptyServerDelaySeconds;
}

// ============================================================================
// Player Count Management
// ============================================================================

int DinoBlocker::GetPlayerCount()
{
    auto* world = AsaApi::GetApiUtils().GetWorld();
    if (!world)
        return 0;

    int count = 0;
    auto& playerControllers = world->PlayerControllerListField();
    for (TWeakObjectPtr<APlayerController> pc : playerControllers)
    {
        if (pc.Get() != nullptr)
            count++;
    }
    return count;
}

// ============================================================================
// Spawn Control Logic
// ============================================================================

void DinoBlocker::StartCountdown()
{
    if (g_State.CountdownActive.load())
        return;

    g_State.CountdownActive.store(true);
    g_State.CountdownStartTime = std::chrono::steady_clock::now();
    
    Log::GetLog()->info("DinoBlocker: Server empty - starting {}s countdown before blocking spawns", GetActiveDelay());
}

void DinoBlocker::CancelCountdown()
{
    if (!g_State.CountdownActive.load())
        return;

    g_State.CountdownActive.store(false);
    Log::GetLog()->info("DinoBlocker: Player joined - countdown cancelled");
}

void DinoBlocker::BlockSpawns()
{
    if (g_State.SpawnsBlocked.load())
        return;

    g_State.SpawnsBlocked.store(true);
    g_State.CountdownActive.store(false);
    
    Log::GetLog()->info("DinoBlocker: Wild dino spawns BLOCKED (server empty)");

    // Execute dino wipe to clear existing wild dinos
    WipeWildDinos();
}

void DinoBlocker::UnblockSpawns()
{
    if (!g_State.SpawnsBlocked.load())
        return;

    g_State.SpawnsBlocked.store(false);
    Log::GetLog()->info("DinoBlocker: Wild dino spawns UNBLOCKED (player joined)");
}

void DinoBlocker::WipeWildDinos()
{
    Log::GetLog()->info("DinoBlocker: Wiping wild dinos...");
    
    auto* cheatManager = AsaApi::GetApiUtils().GetCheatManager();
    if (cheatManager)
    {
        FString command(L"DestroyWildDinos");
        cheatManager->DestroyWildDinos();
        Log::GetLog()->info("DinoBlocker: Wild dinos wiped successfully");
    }
    else
    {
        Log::GetLog()->warn("DinoBlocker: Failed to get CheatManager for dino wipe");
    }
}

void DinoBlocker::CheckCountdown()
{
    if (!g_State.PluginEnabled.load())
        return;

    if (!g_State.CountdownActive.load())
        return;

    auto now = std::chrono::steady_clock::now();
    auto elapsed = std::chrono::duration_cast<std::chrono::seconds>(now - g_State.CountdownStartTime).count();
    auto remaining = GetActiveDelay() - elapsed;

    if (remaining <= 0)
    {
        BlockSpawns();
        return;
    }

    // Log countdown at specific intervals
    if (g_Config.EnableCountdown)
    {
        for (int interval : g_Config.CountdownIntervals)
        {
            if (remaining == interval)
            {
                Log::GetLog()->info("DinoBlocker: Blocking spawns in {} seconds...", remaining);
                break;
            }
        }
    }
}

// ============================================================================
// Hooks
// ============================================================================

// Hook for server ready
DECLARE_HOOK(AShooterGameMode_BeginPlay, void, AShooterGameMode*);
void Hook_AShooterGameMode_BeginPlay(AShooterGameMode* _this)
{
    AShooterGameMode_BeginPlay_original(_this);

    Log::GetLog()->info("DinoBlocker: Server ready - plugin initialized");
    DinoBlocker::g_State.PlayerCount.store(DinoBlocker::GetPlayerCount());
    
    // If server starts empty, start the countdown
    if (DinoBlocker::g_State.PlayerCount.load() == 0)
    {
        DinoBlocker::g_State.LastPlayerLeftTime = std::chrono::steady_clock::now();
        DinoBlocker::StartCountdown();
    }
}

// Hook for player login
DECLARE_HOOK(AShooterGameMode_HandleNewPlayer, bool, AShooterGameMode*, AShooterPlayerController*, UPrimalPlayerData*, AShooterCharacter*, bool);
bool Hook_AShooterGameMode_HandleNewPlayer(AShooterGameMode* _this, AShooterPlayerController* NewPlayer, UPrimalPlayerData* PlayerData, AShooterCharacter* PlayerCharacter, bool bIsFromLogin)
{
    bool result = AShooterGameMode_HandleNewPlayer_original(_this, NewPlayer, PlayerData, PlayerCharacter, bIsFromLogin);

    if (result && NewPlayer)
    {
        int previousCount = DinoBlocker::g_State.PlayerCount.load();
        DinoBlocker::g_State.PlayerCount.store(DinoBlocker::GetPlayerCount());
        
        FString playerName;
        NewPlayer->GetPlayerCharacterName(&playerName);
        
        Log::GetLog()->info("DinoBlocker: Player joined: {} (count: {} -> {})", 
            playerName.ToString(), previousCount, DinoBlocker::g_State.PlayerCount.load());

        // Cancel countdown or unblock spawns
        DinoBlocker::CancelCountdown();
        DinoBlocker::UnblockSpawns();
    }

    return result;
}

// Hook for player logout
DECLARE_HOOK(AShooterGameMode_Logout, void, AShooterGameMode*, AController*);
void Hook_AShooterGameMode_Logout(AShooterGameMode* _this, AController* Exiting)
{
    AShooterGameMode_Logout_original(_this, Exiting);

    int previousCount = DinoBlocker::g_State.PlayerCount.load();
    DinoBlocker::g_State.PlayerCount.store(DinoBlocker::GetPlayerCount());
    
    Log::GetLog()->info("DinoBlocker: Player left (count: {} -> {})", 
        previousCount, DinoBlocker::g_State.PlayerCount.load());

    // Start countdown if server is now empty
    if (DinoBlocker::g_State.PlayerCount.load() == 0)
    {
        DinoBlocker::g_State.LastPlayerLeftTime = std::chrono::steady_clock::now();
        DinoBlocker::StartCountdown();
    }
}

// Hook for dino spawning - this is where we block spawns
DECLARE_HOOK(APrimalDinoCharacter_BeginPlay, void, APrimalDinoCharacter*);
void Hook_APrimalDinoCharacter_BeginPlay(APrimalDinoCharacter* _this)
{
    // Check if this is a wild dino and spawns are blocked
    if (DinoBlocker::g_State.SpawnsBlocked.load() && DinoBlocker::g_State.PluginEnabled.load())
    {
        // Check if dino is wild (not tamed)
        if (_this && _this->TargetingTeamField() < 50000) // Wild dinos have low team IDs
        {
            // Destroy the wild dino immediately
            _this->Destroy(false, false);
            return;
        }
    }

    APrimalDinoCharacter_BeginPlay_original(_this);
}

void DinoBlocker::RegisterHooks()
{
    AsaApi::GetHooks().SetHook("AShooterGameMode.BeginPlay()", 
        Hook_AShooterGameMode_BeginPlay, &AShooterGameMode_BeginPlay_original);
    
    AsaApi::GetHooks().SetHook("AShooterGameMode.HandleNewPlayer_Implementation(AShooterPlayerController*,UPrimalPlayerData*,AShooterCharacter*,bool)", 
        Hook_AShooterGameMode_HandleNewPlayer, &AShooterGameMode_HandleNewPlayer_original);
    
    AsaApi::GetHooks().SetHook("AShooterGameMode.Logout(AController*)", 
        Hook_AShooterGameMode_Logout, &AShooterGameMode_Logout_original);

    AsaApi::GetHooks().SetHook("APrimalDinoCharacter.BeginPlay()", 
        Hook_APrimalDinoCharacter_BeginPlay, &APrimalDinoCharacter_BeginPlay_original);
}

void DinoBlocker::UnregisterHooks()
{
    AsaApi::GetHooks().DisableHook("AShooterGameMode.BeginPlay()", Hook_AShooterGameMode_BeginPlay);
    AsaApi::GetHooks().DisableHook("AShooterGameMode.HandleNewPlayer_Implementation(AShooterPlayerController*,UPrimalPlayerData*,AShooterCharacter*,bool)", Hook_AShooterGameMode_HandleNewPlayer);
    AsaApi::GetHooks().DisableHook("AShooterGameMode.Logout(AController*)", Hook_AShooterGameMode_Logout);
    AsaApi::GetHooks().DisableHook("APrimalDinoCharacter.BeginPlay()", Hook_APrimalDinoCharacter_BeginPlay);
}

// ============================================================================
// RCON Commands
// ============================================================================

void RconStatus(RCONClientConnection* rcon_connection, RCONPacket* rcon_packet, UWorld*)
{
    FString reply;
    
    reply += L"=== DinoBlocker Status ===\n";
    reply += L"Plugin Enabled: ";
    reply += DinoBlocker::g_State.PluginEnabled.load() ? L"Yes\n" : L"No\n";
    reply += L"Player Count: ";
    reply += FString::FromInt(DinoBlocker::g_State.PlayerCount.load());
    reply += L"\n";
    reply += L"Spawns Blocked: ";
    reply += DinoBlocker::g_State.SpawnsBlocked.load() ? L"Yes\n" : L"No\n";
    reply += L"Countdown Active: ";
    reply += DinoBlocker::g_State.CountdownActive.load() ? L"Yes\n" : L"No\n";
    reply += L"Test Mode: ";
    reply += DinoBlocker::g_Config.TestMode ? L"ON\n" : L"OFF\n";
    reply += L"Delay: ";
    reply += FString::FromInt(DinoBlocker::GetActiveDelay());
    reply += L"s\n";
    reply += L"Method: ";
    reply += FString(DinoBlocker::g_Config.Method.c_str());
    reply += L"\n";

    rcon_connection->SendMessageW(rcon_packet->Id, 0, &reply);
}

void RconEnable(RCONClientConnection* rcon_connection, RCONPacket* rcon_packet, UWorld*)
{
    DinoBlocker::g_State.PluginEnabled.store(true);
    FString reply(L"DinoBlocker: Plugin ENABLED");
    rcon_connection->SendMessageW(rcon_packet->Id, 0, &reply);
    Log::GetLog()->info("DinoBlocker: Plugin enabled via RCON");
}

void RconDisable(RCONClientConnection* rcon_connection, RCONPacket* rcon_packet, UWorld*)
{
    DinoBlocker::g_State.PluginEnabled.store(false);
    DinoBlocker::CancelCountdown();
    DinoBlocker::UnblockSpawns();
    FString reply(L"DinoBlocker: Plugin DISABLED");
    rcon_connection->SendMessageW(rcon_packet->Id, 0, &reply);
    Log::GetLog()->info("DinoBlocker: Plugin disabled via RCON");
}

void RconWipe(RCONClientConnection* rcon_connection, RCONPacket* rcon_packet, UWorld*)
{
    DinoBlocker::WipeWildDinos();
    FString reply(L"DinoBlocker: Wild dinos wiped");
    rcon_connection->SendMessageW(rcon_packet->Id, 0, &reply);
}

void RconTestMode(RCONClientConnection* rcon_connection, RCONPacket* rcon_packet, UWorld*)
{
    DinoBlocker::g_Config.TestMode = !DinoBlocker::g_Config.TestMode;
    DinoBlocker::SaveConfig();
    
    FString reply = L"DinoBlocker: Test mode ";
    reply += DinoBlocker::g_Config.TestMode ? L"ENABLED" : L"DISABLED";
    reply += L" (delay: ";
    reply += FString::FromInt(DinoBlocker::GetActiveDelay());
    reply += L"s)";
    
    rcon_connection->SendMessageW(rcon_packet->Id, 0, &reply);
    Log::GetLog()->info("DinoBlocker: Test mode toggled to {} via RCON", 
        DinoBlocker::g_Config.TestMode ? "ON" : "OFF");
}

void RconReload(RCONClientConnection* rcon_connection, RCONPacket* rcon_packet, UWorld*)
{
    DinoBlocker::LoadConfig();
    FString reply(L"DinoBlocker: Configuration reloaded");
    rcon_connection->SendMessageW(rcon_packet->Id, 0, &reply);
}

void DinoBlocker::RegisterCommands()
{
    if (!g_Config.EnableRCONCommands)
        return;

    auto& commands = AsaApi::GetCommands();
    
    FString prefix(g_Config.CommandPrefix.c_str());
    commands.AddRconCommand(prefix + L".status", &RconStatus);
    commands.AddRconCommand(prefix + L".enable", &RconEnable);
    commands.AddRconCommand(prefix + L".disable", &RconDisable);
    commands.AddRconCommand(prefix + L".wipe", &RconWipe);
    commands.AddRconCommand(prefix + L".testmode", &RconTestMode);
    commands.AddRconCommand(prefix + L".reload", &RconReload);
    
    Log::GetLog()->info("DinoBlocker: RCON commands registered with prefix '{}'", g_Config.CommandPrefix);
}

void DinoBlocker::UnregisterCommands()
{
    auto& commands = AsaApi::GetCommands();
    
    FString prefix(g_Config.CommandPrefix.c_str());
    commands.RemoveRconCommand(prefix + L".status");
    commands.RemoveRconCommand(prefix + L".enable");
    commands.RemoveRconCommand(prefix + L".disable");
    commands.RemoveRconCommand(prefix + L".wipe");
    commands.RemoveRconCommand(prefix + L".testmode");
    commands.RemoveRconCommand(prefix + L".reload");
}

// ============================================================================
// Timer for countdown checking
// ============================================================================

void OnTimerCallback()
{
    DinoBlocker::CheckCountdown();
}

// ============================================================================
// Plugin Entry Points
// ============================================================================

extern "C" __declspec(dllexport) void Plugin_Init()
{
    Log::Get().Init("DinoBlockerPlugin");
    Log::GetLog()->info("===================================");
    Log::GetLog()->info("DinoBlockerPlugin v1.0 - Loading...");
    Log::GetLog()->info("===================================");

    // Load configuration
    DinoBlocker::LoadConfig();

    // Register hooks
    DinoBlocker::RegisterHooks();

    // Register RCON commands
    DinoBlocker::RegisterCommands();

    // Set up timer for countdown checking (every second)
    AsaApi::GetCommands().AddOnTimerCallback("DinoBlocker_Timer", &OnTimerCallback);

    // Check if server is already ready
    if (AsaApi::GetApiUtils().GetStatus() == AsaApi::ServerStatus::Ready)
    {
        Log::GetLog()->info("DinoBlocker: Server already ready - initializing state");
        DinoBlocker::g_State.PlayerCount.store(DinoBlocker::GetPlayerCount());
        
        if (DinoBlocker::g_State.PlayerCount.load() == 0)
        {
            DinoBlocker::g_State.LastPlayerLeftTime = std::chrono::steady_clock::now();
            DinoBlocker::StartCountdown();
        }
    }

    Log::GetLog()->info("DinoBlockerPlugin: Initialization complete!");
}

extern "C" __declspec(dllexport) void Plugin_Unload()
{
    Log::GetLog()->info("DinoBlockerPlugin: Unloading...");

    // Remove timer
    AsaApi::GetCommands().RemoveOnTimerCallback("DinoBlocker_Timer");

    // Unregister commands
    DinoBlocker::UnregisterCommands();

    // Unregister hooks
    DinoBlocker::UnregisterHooks();

    // Ensure spawns are unblocked before unloading
    DinoBlocker::g_State.SpawnsBlocked.store(false);

    Log::GetLog()->info("DinoBlockerPlugin: Unloaded successfully");
}
