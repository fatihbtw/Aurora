BeforeAll {
    $script:miscDir = Join-Path $PSScriptRoot "..\..\src_assets\windows\misc"
    $script:vddScript = Join-Path $script:miscDir "vdd\vdd-setup.ps1"

    function Get-ScriptParseError {
        param([string]$Path)

        $tokens = $null
        $errors = $null
        [System.Management.Automation.Language.Parser]::ParseFile(
            (Resolve-Path $Path).Path,
            [ref]$tokens,
            [ref]$errors
        ) | Out-Null
        return $errors
    }
}

Describe "vdd-setup.ps1" {
    It "parses without syntax errors" {
        Get-ScriptParseError -Path $script:vddScript | Should -BeNullOrEmpty
    }

    It "requires a valid action" {
        { & $script:vddScript -Action "bogus" } | Should -Throw
    }

    It "skips removal when Aurora did not install the driver" {
        $output = & $script:vddScript -Action uninstall
        $output | Should -Contain "The Virtual Display Driver was not installed by Aurora, leaving it in place."
    }

    It "fails installation when the bundled driver files are missing" {
        $output = & powershell.exe -NoProfile -ExecutionPolicy Bypass -File $script:vddScript -Action install
        $LASTEXITCODE | Should -Be 1
        ($output -join "`n") | Should -Match "Missing file:"
    }

    It "is called by the install and uninstall wrappers" {
        Get-Content (Join-Path $script:miscDir "vdd\install-vdd.bat") -Raw | Should -Match "vdd-setup.ps1`" -Action install"
        Get-Content (Join-Path $script:miscDir "vdd\uninstall-vdd.bat") -Raw | Should -Match "vdd-setup.ps1`" -Action uninstall"
    }
}

Describe "sunshine-setup.ps1" {
    It "parses without syntax errors" {
        Get-ScriptParseError -Path (Join-Path $script:miscDir "sunshine-setup.ps1") | Should -BeNullOrEmpty
    }
}
