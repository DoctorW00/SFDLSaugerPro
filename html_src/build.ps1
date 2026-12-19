# Compiles webgui/src (Vue SFC source) into ../html (static output, no npm needed).
$ErrorActionPreference = 'Stop'
$src = Join-Path $PSScriptRoot 'src'
$out = Join-Path (Split-Path $PSScriptRoot -Parent) 'html'
if (-not (Test-Path $out)) { New-Item -ItemType Directory -Path $out | Out-Null }

# 1. Template from App.vue -> index.html body
$app = Get-Content (Join-Path $src 'App.vue') -Raw -Encoding UTF8
$tpl = [regex]::Match($app, '(?s)<template>(.*?)</template>').Groups[1].Value.Trim()
$html = @"
<!DOCTYPE html>
<html lang="de">
<head>
<meta charset="utf-8">
<meta name="viewport" content="width=device-width, initial-scale=1">
<title>SFDLSauger Pro WebGUI</title>
<link rel="stylesheet" href="/style.css">
</head>
<body>
<div id="app">
$tpl
</div>
<script src="/vendor/vue.global.prod.js"></script>
<script src="/app.js"></script>
</body>
</html>
"@
Set-Content -Path (Join-Path $out 'index.html') -Value $html -Encoding UTF8

# 2. Script from App.vue -> app.js (global Vue build, no bundler)
$script = [regex]::Match($app, '(?s)<script>(.*?)</script>').Groups[1].Value
$script = $script -replace "import \{([^}]*)\} from 'vue';", 'const {$1} = Vue;'
$script = $script -replace 'export default \{', 'const App = {'
$script = "const { createApp } = Vue;`r`n$script"
$script += "`r`ncreateApp(App).mount('#app');"
Set-Content -Path (Join-Path $out 'app.js') -Value $script -Encoding UTF8

# 3. Styles
Copy-Item (Join-Path $src 'style.css') (Join-Path $out 'style.css') -Force
Write-Host 'webgui -> html: OK'