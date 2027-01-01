# The disc image, by Windows' own disc writer (IMAPI2):  pwsh -File tools/make_iso.ps1 folder out.iso LABEL
param([Parameter(Mandatory)][string]$Folder, [Parameter(Mandatory)][string]$Out, [string]$Label = 'RUSTY94GOLD')
$ErrorActionPreference = 'Stop'
Add-Type -TypeDefinition @'
using System; using System.IO; using System.Runtime.InteropServices; using System.Runtime.InteropServices.ComTypes;
public static class IsoOut {
    public static long Save(object image, string path) {
        var s = (IStream)image; var b = new byte[1 << 20]; long sum = 0; IntPtr n = Marshal.AllocHGlobal(4);
        try { using (var f = File.Create(path)) for (;;) { s.Read(b, b.Length, n); int k = Marshal.ReadInt32(n); if (k <= 0) break; f.Write(b, 0, k); sum += k; } }
        finally { Marshal.FreeHGlobal(n); }
        return sum;
    }
}
'@
$fs = New-Object -ComObject IMAPI2FS.MsftFileSystemImage
$fs.FileSystemsToCreate = 3        # ISO 9660 and Joliet, as a disc of 1998
$fs.VolumeName = $Label
$fs.FreeMediaBlocks = 359424       # a CD of 80 minutes: more than that and it refuses
$fs.Root.AddTree((Resolve-Path -LiteralPath $Folder).Path, $false)
$n = [IsoOut]::Save($fs.CreateResultImage().ImageStream, $ExecutionContext.SessionState.Path.GetUnresolvedProviderPathFromPSPath($Out))
"ok $Out $([math]::Round($n / 1MB, 1)) MB"
