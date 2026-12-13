# Aurora Virtual Display Driver setup
# Installs or removes the optional Virtual Display Driver (VirtualDrivers/Virtual-Display-Driver, MIT)
# that the Aurora installer bundles in tools\vdd.
# Usage: vdd-setup.ps1 -Action [install|uninstall]

param(
    [Parameter(Mandatory = $true)]
    [ValidateSet("install", "uninstall")]
    [string]$Action
)

$ErrorActionPreference = "Stop"

$ScriptDir = Split-Path -Parent $MyInvocation.MyCommand.Path
$RootDir = Split-Path -Parent $ScriptDir
$VddDir = Join-Path $RootDir "tools\vdd"
$NefCon = Join-Path $VddDir "nefconw.exe"
$InfPath = Join-Path $VddDir "MttVDD.inf"
$CatalogPath = Join-Path $VddDir "mttvdd.cat"
$DefaultSettings = Join-Path $VddDir "vdd_settings.xml"

# Marker written when Aurora created the device, so uninstall never removes a driver the user installed separately
$MarkerPath = Join-Path $VddDir "installed-by-aurora"

$HardwareId = "Root\MttVDD"
$DisplayClassGuid = "{4D36E968-E325-11CE-BFC1-08002BE10318}"

# The driver reads its settings from this folder unless HKLM\SOFTWARE\MikeTheTech\VirtualDisplayDriver\VDDPATH is set
$SettingsDir = "C:\VirtualDisplayDriver"

function Test-VddDevicePresent {
    $devices = Get-PnpDevice -ErrorAction SilentlyContinue | Where-Object {
        $_.HardwareID -contains $HardwareId
    }
    return [bool]$devices
}

function Add-DriverPublisherTrust {
    # Trust the publisher certificate of the signed driver catalog, so Windows installs it without a prompt.
    # Only the signing certificate is added; certificate authorities stay untouched.
    $certificates = New-Object System.Security.Cryptography.X509Certificates.X509Certificate2Collection
    $certificates.Import([System.IO.File]::ReadAllBytes($CatalogPath))

    $store = New-Object System.Security.Cryptography.X509Certificates.X509Store("TrustedPublisher", "LocalMachine")
    $store.Open([System.Security.Cryptography.X509Certificates.OpenFlags]::ReadWrite)
    try {
        foreach ($certificate in $certificates) {
            $constraints = $certificate.Extensions | Where-Object {
                $_ -is [System.Security.Cryptography.X509Certificates.X509BasicConstraintsExtension]
            }
            if ($constraints -and $constraints.CertificateAuthority) {
                continue
            }
            Write-Output "Trusting driver publisher: $($certificate.Subject)"
            $store.Add($certificate)
        }
    } finally {
        $store.Close()
    }
}

if ($Action -eq "install") {
    foreach ($file in @($NefCon, $InfPath, $CatalogPath)) {
        if (-not (Test-Path $file)) {
            Write-Output "Missing file: $file"
            exit 1
        }
    }

    $alreadyPresent = Test-VddDevicePresent
    if ($alreadyPresent) {
        Write-Output "A Virtual Display Driver device already exists, updating its driver only."
    }

    if (-not (Test-Path (Join-Path $SettingsDir "vdd_settings.xml"))) {
        New-Item -ItemType Directory -Path $SettingsDir -Force | Out-Null
        Copy-Item -Path $DefaultSettings -Destination (Join-Path $SettingsDir "vdd_settings.xml")
        Write-Output "Created default settings in $SettingsDir"
    }

    Add-DriverPublisherTrust

    & $NefCon install $InfPath $HardwareId --no-duplicates
    $exitCode = $LASTEXITCODE
    if ($exitCode -ne 0 -and $exitCode -ne 3010) {
        Write-Output "Driver installation failed with exit code $exitCode"
        exit $exitCode
    }

    if (-not $alreadyPresent) {
        Set-Content -Path $MarkerPath -Value "Root\MttVDD device created by the Aurora installer"
    }
    if ($exitCode -eq 3010) {
        Write-Output "Virtual Display Driver installed. A restart is required to finish."
    } else {
        Write-Output "Virtual Display Driver installed."
    }
    exit 0
}

# uninstall
if (-not (Test-Path $MarkerPath)) {
    Write-Output "The Virtual Display Driver was not installed by Aurora, leaving it in place."
    exit 0
}

& $NefCon --remove-device-node --hardware-id $HardwareId --class-guid $DisplayClassGuid
$exitCode = $LASTEXITCODE
Remove-Item -Path $MarkerPath -Force -ErrorAction SilentlyContinue
if ($exitCode -ne 0 -and $exitCode -ne 3010) {
    Write-Output "Driver removal failed with exit code $exitCode"
    exit $exitCode
}
Write-Output "Virtual Display Driver removed. Settings in $SettingsDir were kept."
exit 0
