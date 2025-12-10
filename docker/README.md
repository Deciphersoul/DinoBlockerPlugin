# DinoBlockerPlugin Test Server

This Docker setup uses the [POK ASA Server](https://github.com/Acekorneya/Ark-Survival-Ascended-Server) image with AsaApi enabled for plugin testing.

## Prerequisites

- Docker and Docker Compose installed
- At least 16GB RAM available for the container
- Plugin DLL built and ready

## Quick Start

1. **Build the plugin** (from the root of the repository):
   ```powershell
   msbuild DinoBlockerPlugin.sln /p:Configuration=Release /p:Platform=x64
   ```

2. **Copy plugin files to the plugins directory**:
   ```powershell
   mkdir docker\plugins\DinoBlockerPlugin
   copy out\DinoBlockerPlugin.dll docker\plugins\DinoBlockerPlugin\
   copy configs\PluginInfo.json docker\plugins\DinoBlockerPlugin\
   copy configs\config.json docker\plugins\DinoBlockerPlugin\
   ```

3. **Start the test server**:
   ```bash
   cd docker
   docker-compose up -d
   ```

4. **View logs**:
   ```bash
   docker-compose logs -f
   ```

5. **Stop the server**:
   ```bash
   docker-compose down
   ```

## Server Details

| Setting | Value |
|---------|-------|
| Server Name | DinoBlockerTestServer |
| Map | The Island |
| Game Port | 7777 |
| Query Port | 27015 |
| RCON Port | 27020 |
| Server Password | testpass |
| Admin Password | adminpass123 |

## RCON Commands

Connect to RCON using any RCON client (e.g., mcrcon, rcon-cli):

```bash
# Example using mcrcon
mcrcon -H localhost -P 27020 -p adminpass123 "dinoblocker.status"
```

### Available Commands

| Command | Description |
|---------|-------------|
| `dinoblocker.status` | Show current plugin state |
| `dinoblocker.enable` | Enable the plugin |
| `dinoblocker.disable` | Disable the plugin |
| `dinoblocker.wipe` | Manually wipe wild dinos |
| `dinoblocker.testmode` | Toggle test mode (10s delay) |
| `dinoblocker.reload` | Reload configuration |

## Test Mode

For faster testing, enable test mode which reduces the empty server delay to 10 seconds:

```bash
mcrcon -H localhost -P 27020 -p adminpass123 "dinoblocker.testmode"
```

Or set in `config.json`:
```json
{
  "General": {
    "TestMode": true,
    "TestModeDelaySeconds": 10
  }
}
```

## Troubleshooting

### Plugin not loading
1. Check that `API=TRUE` is set in docker-compose.yml
2. Verify the plugin DLL is in `docker/plugins/DinoBlockerPlugin/`
3. Check logs for errors: `docker-compose logs -f`

### Server won't start
1. Ensure ports 7777, 27015, and 27020 are not in use
2. Check Docker has enough memory allocated
3. On first run, the server needs to download game files (this takes time)

### Can't connect via RCON
1. Verify RCON_ENABLED=TRUE
2. Check port 27020 is exposed
3. Use the correct admin password (adminpass123)
