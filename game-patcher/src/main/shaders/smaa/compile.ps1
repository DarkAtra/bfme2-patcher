# Compiles passes.hlsl into ..\..\headers\smaa\shaders.h with the Windows SDK's fxc.exe. Run it after changing a shader.
param([string]$Fxc = '')

$ErrorActionPreference = 'Stop'
if (-not $Fxc) {
    $Fxc = Get-ChildItem 'C:\Program Files (x86)\Windows Kits\10\bin\*\x86\fxc.exe' | Sort-Object FullName | Select-Object -Last 1 -ExpandProperty FullName
}
$passes = @('edgesVertex', 'edgesPixel', 'weightsVertex', 'weightsPixel', 'blendVertex', 'blendPixel')
$text = "#pragma once`n`n// Compiled from shaders/smaa/passes.hlsl by compile.ps1, not written by hand.`n`nnamespace smaa_shaders {`n"
foreach ($pass in $passes) {
    $profile = if ($pass.EndsWith('Vertex')) { 'vs_3_0' } else { 'ps_3_0' }
    $object = [IO.Path]::GetTempFileName()
    & $Fxc /nologo /O3 /T $profile /E $pass /Fo $object (Join-Path $PSScriptRoot 'passes.hlsl') | Out-Host
    if ($LASTEXITCODE -ne 0) { throw "$pass does not compile" }
    $bytes = [IO.File]::ReadAllBytes($object)
    $text += "`n    alignas(4) constexpr unsigned char $pass[] = {"
    for ($i = 0; $i -lt $bytes.Length; $i++) {
        $text += if ($i % 24 -eq 0) { "`n        " } else { ' ' }
        $text += '0x{0:x2},' -f $bytes[$i]
    }
    $text += "`n    };`n"
}
$text += "}`n"
[IO.File]::WriteAllText((Join-Path $PSScriptRoot '..\..\headers\smaa\shaders.h'), $text)
