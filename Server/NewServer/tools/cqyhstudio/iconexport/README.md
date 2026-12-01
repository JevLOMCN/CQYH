# iconexport

Command-line exporter: reads icon references (`Package.Object`) from the game tables and exports the Texture2D to PNG.

Tables (setting dir): item.txt / item_armor.txt (DisplayIcon, DisplayLargeIcon), mount.txt (Icon), wings.txt (IconPath).
Packages are found by file name (`<Package>.upk`) anywhere under the client-export root.

## Build / run

    dotnet build -c Release
    dotnet bin\Release\net8.0-windows\iconexport.dll "H:\1.05 Client Export" <outDir> [settingDir]

`settingDir` defaults to `..\..\..\bin\commonconfig\setting` relative to the NewServer tools tree
(i.e. `Server\NewServer\bin\commonconfig\setting`). Output: `<outDir>\<Package>\<Object>.png` (largest mip)
and `<outDir>\_failures.log`. Counts are printed at the end.

## Notes

- `lib\` holds prebuilt Eliot.UELib / UpkManager.Dds / UpkManager.Lzo (copied from the Eternal-Legend tools) plus
  the native `lzo2_64.dll` (textures use LZO chunks). Requires Windows x64, .NET 8.
- Eliot.UELib prints verbose diagnostics to stdout; redirect to a file if needed.
- Windows file names are case-insensitive, so objects differing only by case overwrite each other.
- Not part of the CMake build.
