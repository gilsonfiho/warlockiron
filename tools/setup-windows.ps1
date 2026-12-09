# Instala as ferramentas de desenvolvimento via winget (algumas pedem administrador).
$ErrorActionPreference = 'Continue'
$pkgs = @(
    'Git.Git', 'GitHub.cli', 'Kitware.CMake', 'Ninja-build.Ninja',
    'BlenderFoundation.Blender', 'Microsoft.VisualStudioCode'
)
foreach ($p in $pkgs) {
    winget install --id $p -e --accept-source-agreements --accept-package-agreements --silent
}
# Compilador C++ (MSVC Build Tools com workload de C++)
winget install --id Microsoft.VisualStudio.2022.BuildTools -e --silent `
    --override "--wait --passive --add Microsoft.VisualStudio.Workload.VCTools --includeRecommended"
foreach ($e in 'ms-vscode.cpptools', 'ms-vscode.cmake-tools', 'cesium.gltf-vscode') {
    code --install-extension $e
}
