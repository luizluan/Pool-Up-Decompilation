# Pool 'm Up Windows Package

This package contains the current Windows prototype. The ball and cue rendering, original shot controls and full-match parity are still under development.

Extract the ZIP into a folder and open `poolup_cli.exe`. Select `PoolEmUp.MSF` from your own copy of the game or select a preinstalled ZIP containing that file. You can also drag the file onto the executable in File Explorer.

To supply a file from PowerShell, pass its path as the only argument.

```powershell
.\poolup_cli.exe "C:\Games\Pool 'm Up\Media\PoolEmUp.MSF"
```

The program checks the MSF against the supported release's SHA-256 fingerprint. It reads ZIP entries into memory and does not run installers or send files over the network.
