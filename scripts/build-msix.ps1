param(
    [switch]$Rebuild,
    [switch]$SelfSign
)

$ErrorActionPreference = "Stop"

$repoRoot = Split-Path -Parent $PSScriptRoot
$tauriConfPath = Join-Path $repoRoot "src-tauri\tauri.conf.json"
$tauriConf = Get-Content $tauriConfPath -Raw | ConvertFrom-Json
$rawVersion = [string]$tauriConf.version
$msixVersion = if ($rawVersion -match '^\d+\.\d+\.\d+$') { "$rawVersion.0" } else { $rawVersion }

if ($Rebuild) {
    Write-Host "Building C++ gili_ui.dll (Release)..." -ForegroundColor Cyan
    & powershell -ExecutionPolicy Bypass -File (Join-Path $repoRoot "cpp-taskbar\scripts\build.ps1") -Config Release
    if ($LASTEXITCODE -ne 0) { exit $LASTEXITCODE }

    Write-Host "Building Tauri release binary..." -ForegroundColor Cyan
    Push-Location $repoRoot
    try {
        npm run build:nosign
        if ($LASTEXITCODE -ne 0) { exit $LASTEXITCODE }
    } finally {
        Pop-Location
    }
}

$exePath = Join-Path $repoRoot "src-tauri\target\release\gili.exe"
$dllPath = Join-Path $repoRoot "cpp-taskbar\build\gili_ui.dll"
if (-not (Test-Path $exePath)) {
    throw "gili.exe not found at $exePath. Run with -Rebuild or run 'npm run build:nosign' first."
}
if (-not (Test-Path $dllPath)) {
    throw "gili_ui.dll not found at $dllPath. Build cpp-taskbar Release first."
}

$kitsBin = "${env:ProgramFiles(x86)}\Windows Kits\10\bin"
$makeappx = Get-ChildItem $kitsBin -Recurse -Filter "makeappx.exe" -ErrorAction SilentlyContinue |
    Where-Object { $_.FullName -match "\\x64\\" } |
    Sort-Object FullName |
    Select-Object -Last 1 -ExpandProperty FullName
if (-not $makeappx) {
    throw "makeappx.exe not found in Windows 10/11 SDK ($kitsBin)."
}

$sdkBinDir = Split-Path -Parent $makeappx
$signtool = Join-Path $sdkBinDir "signtool.exe"

$msixRoot = Join-Path $repoRoot "src-tauri\target\release\bundle\msix"
$stageDir = Join-Path $msixRoot "stage"
$assetsDir = Join-Path $stageDir "Assets"
if (Test-Path $stageDir) {
    Remove-Item $stageDir -Recurse -Force
}
New-Item -ItemType Directory -Force -Path $assetsDir | Out-Null

Copy-Item $exePath (Join-Path $stageDir "gili.exe") -Force
Copy-Item $dllPath (Join-Path $stageDir "gili_ui.dll") -Force

# Bundle native C++ runtime assets (greeting videos, AI logos, app logos, gili icons, pixel fonts, macOS icons)
$publicSrc = Join-Path $repoRoot "public"
$publicDst = Join-Path $stageDir "public"
New-Item -ItemType Directory -Force -Path $publicDst | Out-Null
foreach ($file in @("logo-greating.mp4", "gili-greating-light.mp4")) {
    $srcFile = Join-Path $publicSrc $file
    if (Test-Path $srcFile) {
        Copy-Item $srcFile (Join-Path $publicDst $file) -Force
    }
}
foreach ($relDir in @("assets\ai", "logo", "gili-icons", "fonts", "icons\macos")) {
    $srcDir = Join-Path $publicSrc $relDir
    if (Test-Path $srcDir) {
        $dstDir = Join-Path $publicDst $relDir
        New-Item -ItemType Directory -Force -Path (Split-Path -Parent $dstDir) | Out-Null
        Copy-Item $srcDir $dstDir -Recurse -Force
    }
}

$iconsDir = Join-Path $repoRoot "src-tauri\icons"
$requiredIcons = @(
    "StoreLogo.png",
    "Square44x44Logo.png",
    "Square71x71Logo.png",
    "Square150x150Logo.png",
    "Square310x310Logo.png"
)
foreach ($icon in $requiredIcons) {
    $src = Join-Path $iconsDir $icon
    if (-not (Test-Path $src)) {
        throw "Required MSIX icon not found: $src"
    }
    Copy-Item $src (Join-Path $assetsDir $icon) -Force
}

# Generate Wide310x150Logo.png from Square150x150Logo.png centered on transparent canvas
Add-Type -AssemblyName System.Drawing
$widePath = Join-Path $assetsDir "Wide310x150Logo.png"
$srcBmp = [System.Drawing.Bitmap]::new((Join-Path $iconsDir "Square150x150Logo.png"))
$wideBmp = [System.Drawing.Bitmap]::new(310, 150, [System.Drawing.Imaging.PixelFormat]::Format32bppArgb)
$gfx = [System.Drawing.Graphics]::FromImage($wideBmp)
try {
    $gfx.Clear([System.Drawing.Color]::Transparent)
    $gfx.InterpolationMode = [System.Drawing.Drawing2D.InterpolationMode]::HighQualityBicubic
    $drawSize = 110
    $dx = [int]((310 - $drawSize) / 2)
    $dy = [int]((150 - $drawSize) / 2)
    $gfx.DrawImage($srcBmp, $dx, $dy, $drawSize, $drawSize)
    $wideBmp.Save($widePath, [System.Drawing.Imaging.ImageFormat]::Png)
} finally {
    $gfx.Dispose()
    $wideBmp.Dispose()
    $srcBmp.Dispose()
}

$manifestXml = @"
<?xml version="1.0" encoding="utf-8"?>
<Package
  xmlns="http://schemas.microsoft.com/appx/manifest/foundation/windows10"
  xmlns:uap="http://schemas.microsoft.com/appx/manifest/uap/windows10"
  xmlns:uap5="http://schemas.microsoft.com/appx/manifest/uap/windows10/5"
  xmlns:rescap="http://schemas.microsoft.com/appx/manifest/foundation/windows10/restrictedcapabilities"
  IgnorableNamespaces="uap uap5 rescap">

  <Identity
    Name="GiliIsland.GiliNotch"
    Publisher="CN=4D18CDBD-3C41-4AE2-A92F-251D11EA7090"
    Version="$msixVersion"
    ProcessorArchitecture="x64" />

  <Properties>
    <DisplayName>Gili Notch</DisplayName>
    <PublisherDisplayName>Gili Island</PublisherDisplayName>
    <Description>Interactive Dynamic Island notch and productivity HUD for Windows.</Description>
    <Logo>Assets\StoreLogo.png</Logo>
  </Properties>

  <Resources>
    <Resource Language="en-us" />
  </Resources>

  <Dependencies>
    <TargetDeviceFamily Name="Windows.Desktop" MinVersion="10.0.17763.0" MaxVersionTested="10.0.26100.0" />
  </Dependencies>

  <Capabilities>
    <rescap:Capability Name="runFullTrust" />
  </Capabilities>

  <Applications>
    <Application Id="GILI" Executable="gili.exe" EntryPoint="Windows.FullTrustApplication">
      <uap:VisualElements
        DisplayName="Gili Notch"
        Description="Interactive Dynamic Island notch and productivity HUD for Windows."
        BackgroundColor="transparent"
        Square150x150Logo="Assets\Square150x150Logo.png"
        Square44x44Logo="Assets\Square44x44Logo.png">
        <uap:DefaultTile
          ShortName="Gili"
          Square71x71Logo="Assets\Square71x71Logo.png"
          Square310x310Logo="Assets\Square310x310Logo.png"
          Wide310x150Logo="Assets\Wide310x150Logo.png" />
      </uap:VisualElements>
      <Extensions>
        <uap5:Extension Category="windows.startupTask" Executable="gili.exe" EntryPoint="Windows.FullTrustApplication">
          <uap5:StartupTask TaskId="GiliStartupTask" Enabled="true" DisplayName="Gili Notch" />
        </uap5:Extension>
      </Extensions>
    </Application>
  </Applications>
</Package>
"@

$manifestPath = Join-Path $stageDir "AppxManifest.xml"
[System.IO.File]::WriteAllText($manifestPath, $manifestXml, [System.Text.UTF8Encoding]::new($false))

$outMsix = Join-Path $msixRoot "GiliNotch_${msixVersion}_x64.msix"
if (Test-Path $outMsix) {
    Remove-Item $outMsix -Force
}

Write-Host "Packing MSIX with $makeappx ..." -ForegroundColor Cyan
& $makeappx pack /d $stageDir /p $outMsix /o
if ($LASTEXITCODE -ne 0) {
    throw "makeappx pack failed with exit code $LASTEXITCODE"
}

if ($SelfSign) {
    if (-not (Test-Path $signtool)) {
        throw "signtool.exe not found at $signtool"
    }
    $subject = "CN=4D18CDBD-3C41-4AE2-A92F-251D11EA7090"
    $cert = Get-ChildItem Cert:\CurrentUser\My |
        Where-Object { $_.Subject -eq $subject -and $_.HasPrivateKey } |
        Select-Object -First 1
    if (-not $cert) {
        Write-Host "Creating local self-signed certificate for $subject ..." -ForegroundColor Yellow
        $cert = New-SelfSignedCertificate `
            -Type Custom `
            -Subject $subject `
            -KeyUsage DigitalSignature `
            -FriendlyName "Gili Notch Local MSIX Dev Cert" `
            -CertStoreLocation "Cert:\CurrentUser\My" `
            -TextExtension @("2.5.29.37={text}1.3.6.1.5.5.7.3.3", "2.5.29.19={text}")
    }
    & $signtool sign /fd SHA256 /sha1 $cert.Thumbprint $outMsix
    if ($LASTEXITCODE -ne 0) {
        throw "signtool failed with exit code $LASTEXITCODE"
    }
    Write-Host "Signed MSIX with local cert thumbprint: $($cert.Thumbprint)" -ForegroundColor Green
}

$info = Get-Item $outMsix
Write-Host ""
Write-Host "MSIX ready: $($info.FullName) ($([math]::Round($info.Length / 1MB, 2)) MB)" -ForegroundColor Green
