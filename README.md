# DinoBlockerPlugin

An ASA (ARK: Survival Ascended) server plugin that automatically manages wild dino spawns based on player presence to reduce server load.

## Features

- **Automatic Detection**: Monitors player join/leave events in real-time
- **Spawn Blocking**: Prevents wild dinos from spawning when the server is empty
- **Configurable Delay**: Customizable countdown before activating spawn control
- **Wild Dino Wipe**: Automatically wipes existing wild dinos when blocking activates
- **RCON Commands**: Full server administration via RCON
- **Test Mode**: Quick testing with reduced timers
- **Hot Reload**: Reload configuration without server restart

## How It Works

1. When the last player leaves the server, a countdown begins
2. After the configured delay (default: 30 minutes), wild dino spawns are blocked
3. Existing wild dinos are wiped to reduce server load
4. When a player joins, spawns are immediately re-enabled
5. Dinos naturally respawn as the server is active again

## Installation

1. Download the latest release from [Releases](../../releases)
2. Extract `DinoBlockerPlugin.dll`, `PluginInfo.json`, and `config.json`
3. Place them in your server's plugin directory:
   ```
   ShooterGame/Binaries/Win64/ArkApi/Plugins/DinoBlockerPlugin/
   ```
4. Restart your server

## Configuration

Edit `config.json` to customize behavior:

```json
{
    "General": {
        "EmptyServerDelaySeconds": 1800,    // 30 minutes before activation
        "TestMode": false,                   // Enable for 10 second delay
        "TestModeDelaySeconds": 10,
        "LogLevel": "info"
    },
    "SpawnControl": {
        "Method": "block",                   // block, pause, or wipe
        "WipeIntervalSeconds": 300,          // For wipe method only
        "CountdownWarningSeconds": 60
    },
    "Notifications": {
        "EnableCountdown": true,
        "EnableStatusMessages": true,
        "CountdownIntervals": [60, 30, 10, 5, 4, 3, 2, 1]
    },
    "RCON": {
        "EnableCommands": true,
        "CommandPrefix": "dinoblocker"
    }
}
```

## RCON Commands

| Command | Description |
|---------|-------------|
| `dinoblocker.status` | Show current plugin state (player count, spawn status, etc.) |
| `dinoblocker.enable` | Enable the plugin |
| `dinoblocker.disable` | Disable the plugin (unblocks spawns) |
| `dinoblocker.wipe` | Manually wipe all wild dinos |
| `dinoblocker.testmode` | Toggle test mode on/off |
| `dinoblocker.reload` | Reload configuration from file |

### Example Usage

```bash
# Check status
mcrcon -H your-server -P 27020 -p adminpass "dinoblocker.status"

# Enable test mode for quick testing
mcrcon -H your-server -P 27020 -p adminpass "dinoblocker.testmode"

# Force wipe wild dinos
mcrcon -H your-server -P 27020 -p adminpass "dinoblocker.wipe"
```

## Building from Source

### Requirements

- Visual Studio 2022 with "Desktop development with C++" workload
- MSVC v14.39 toolset (installed via Visual Studio Installer)
- vcpkg integrated (`vcpkg integrate install`)

### Build Steps

1. Clone the repository with submodules:
   ```bash
   git clone --recursive https://github.com/Deciphersoul/DinoBlockerPlugin.git
   ```

2. Download AsaApi.lib from [releases](https://github.com/ArkServerApi/AsaApi/releases) and place in `extern/AsaApi/out_lib/`

3. Open `DinoBlockerPlugin.sln` in Visual Studio

4. Build in Release x64 configuration

5. Output will be in the `out/` directory

## Docker Test Server

A Docker Compose configuration is provided for testing. See [docker/README.md](docker/README.md) for details.

```bash
cd docker
docker-compose up -d
```

## Requirements

- ARK: Survival Ascended Dedicated Server
- [AsaApi](https://github.com/ArkServerApi/AsaApi) v1.19 or later

## License

MIT License - See [LICENSE](LICENSE) for details.

## Contributing

Contributions are welcome! Please feel free to submit a Pull Request.

## Support

- [GitHub Issues](../../issues) - Bug reports and feature requests
- [Discussions](../../discussions) - Questions and general discussion
