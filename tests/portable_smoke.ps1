#requires -Version 7.4
param([Parameter(Mandatory)][string]$dir,[Parameter(Mandatory)][string]$fixtureRoot,[string]$paragraphFixture,
      [string]$clippingFixture,[string]$exposureFixture,[string]$externalClipFixture,[string]$designFixture,[string]$groupFixture,
      [string]$lookFixture,[string]$textFixture,[string]$expandedFixture,[string]$mixedFixture,[string]$styledFixture)
$ErrorActionPreference='Stop'
$exe=Join-Path $dir '图像编辑器.exe'
$profileDirectory=(New-Item -ItemType Directory -Path (Join-Path $dir ("test-profile-" + [Guid]::NewGuid().ToString("N")))).FullName
$sample=Join-Path $dir '晚风入画.psd'
$exeSha=(Get-FileHash -LiteralPath $exe).Hash
Add-Type -TypeDefinition @'
using System;
using System.Runtime.InteropServices;
using System.Text;
public class EditorCheck {
 public delegate bool Callback(IntPtr hwnd, IntPtr data);
 [DllImport("user32.dll")] static extern bool EnumThreadWindows(uint id, Callback cb, IntPtr arg);
 [DllImport("user32.dll",CharSet=CharSet.Unicode)] static extern int GetClassName(IntPtr h, StringBuilder name, int n);
 [DllImport("user32.dll",CharSet=CharSet.Unicode)] static extern int GetWindowText(IntPtr h, StringBuilder text, int n);
 [DllImport("user32.dll")] public static extern bool PostMessage(IntPtr h, uint msg, IntPtr w, IntPtr l);
 public static string Title(IntPtr h) {
    var text = new StringBuilder(500);
    GetWindowText(h,text,text.Capacity); return text.ToString();
 }
 public static IntPtr Find(uint thread) {
    IntPtr found = IntPtr.Zero;
    EnumThreadWindows(thread, delegate(IntPtr h, IntPtr p) {
        var name = new StringBuilder(100);
        GetClassName(h,name,100);
        if(name.ToString()=="OfflineImageWindow")found=h;
        return true;
    },IntPtr.Zero);
    return found;
 }
}
'@
$output=@("Version "+(Get-Item -LiteralPath $exe).VersionInfo.FileVersion,"SHA256 "+$exeSha)

$cases=@(
    @('demo','','分层示例'),
    @('psd',$sample,'晚风入画'),
    @('RXP',(Join-Path $dir '光影练习.rxp'),'光影练习.rxp'),
    @('DNG',(Join-Path $fixtureRoot 'synthetic.dng'),'synthetic.dng'),
    @('NEF',(Join-Path $fixtureRoot 'nikon.NEF'),'nikon.NEF'),
    @('CMYK',(Join-Path $fixtureRoot 'ink.tif'),'ink.tif'),
    @('HDR',(Join-Path $fixtureRoot 'hdr-out.tif'),'hdr-out.tif'),
    @('PNG16',(Join-Path $fixtureRoot 'deep.png'),'deep.png')
)
if ($paragraphFixture){
    $cases += ,@('RXP3',(Resolve-Path -LiteralPath $paragraphFixture).Path,(Split-Path -Leaf $paragraphFixture))
}
if ($clippingFixture){
    $cases += ,@('RXP4',(Resolve-Path -LiteralPath $clippingFixture).Path,(Split-Path -Leaf $clippingFixture))
}
if ($exposureFixture){
    $cases += ,@('RXP5',(Resolve-Path -LiteralPath $exposureFixture).Path,(Split-Path -Leaf $exposureFixture))
}
if ($externalClipFixture){
    $cases += ,@('PSD clipping',(Resolve-Path -LiteralPath $externalClipFixture).Path,(Split-Path -Leaf $externalClipFixture))
}
if ($designFixture){
    $cases += ,@('RXP6',(Resolve-Path -LiteralPath $designFixture).Path,(Split-Path -Leaf $designFixture))
}
if ($groupFixture){
    $cases += ,@('PSD group',(Resolve-Path -LiteralPath $groupFixture).Path,(Split-Path -Leaf $groupFixture))
}
if ($lookFixture){
    $cases += ,@('RXP7',(Resolve-Path -LiteralPath $lookFixture).Path,(Split-Path -Leaf $lookFixture))
}
if ($textFixture){
    $cases += ,@('Live text',(Resolve-Path -LiteralPath $textFixture).Path,(Split-Path -Leaf $textFixture))
}
if ($expandedFixture){
    $cases += ,@('RXP8',(Resolve-Path -LiteralPath $expandedFixture).Path,(Split-Path -Leaf $expandedFixture))
}
if ($mixedFixture){
    $cases += ,@('RXP9',(Resolve-Path -LiteralPath $mixedFixture).Path,(Split-Path -Leaf $mixedFixture))
}
if ($styledFixture){
    $cases += ,@('RXP10',(Resolve-Path -LiteralPath $styledFixture).Path,(Split-Path -Leaf $styledFixture))
}
foreach($case in $cases){
    $kind,$inputPath,$expected=$case
    if($inputPath){$fileHash=(Get-FileHash -LiteralPath $inputPath).Hash}
    $opts=@{FilePath=$exe;WorkingDirectory=$dir;WindowStyle='Hidden';PassThru=$true;Environment=@{LOCALAPPDATA=$profileDirectory}}
    if($inputPath){$opts.ArgumentList='"'+$inputPath+'"'}
    $p=Start-Process @opts
    try {
        $found=[IntPtr]::Zero
        $ok=$false
        for($i=0;$i -lt 200 -and !$p.HasExited;$i++){
            Start-Sleep -Milliseconds 100
            $p.Refresh()
            foreach($thread in $p.Threads){
                $h=[EditorCheck]::Find($thread.Id)
                if ($h -ne [IntPtr]::Zero) { $found=$h; break }
            }
            if($found -ne [IntPtr]::Zero){
                $title=[EditorCheck]::Title($found)
                if($title.Contains($expected)){
                    $ok=$true
                    break
                }
            }
        }
        if($found -eq [IntPtr]::Zero){throw "Window not found for isolated test process"}
        Start-Sleep -Milliseconds 550
        $p.Refresh()
        $peakValue=$p.PeakWorkingSet64
        $output+="$kind title=$title peakWS=$($p.PeakWorkingSet64)"
        [void][EditorCheck]::PostMessage($found,0x10,[IntPtr]::Zero,[IntPtr]::Zero)
        if(!$p.WaitForExit(15000) -or $p.ExitCode -ne 0 -or !$ok){throw "Smoke check failed for $kind, title '$title'"}
        if($inputPath -and (Get-FileHash -LiteralPath $inputPath).Hash -ne $fileHash){throw 'Sample changed'}
        if($peakValue -gt 100000000){throw 'Memory'}
    } finally {
        if (-not $p.HasExited) { Stop-Process -Id $p.Id }
    }
}
$output+='PASS'
$output|Set-Content -Encoding UTF8 (Join-Path $dir 'portable.txt')
$output
