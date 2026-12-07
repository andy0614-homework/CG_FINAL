# powershell 7 + 唯讀環境掃描
# 輸出 Markdown 報告到標準輸出。只讀取資訊，不修改系統。

$ErrorActionPreference = 'SilentlyContinue'

$TOOL_GROUPS = [ordered]@{
    '語言與執行環境' = @('node', 'python', 'py', 'go', 'rustc', 'java', 'javac', 'dotnet', 'ruby', 'php', 'deno', 'bun')
    '套件管理器'     = @('npm', 'pnpm', 'yarn', 'pip', 'uv', 'cargo', 'gem', 'composer', 'winget', 'choco', 'scoop')
    '建置與版本控制' = @('git', 'make', 'cmake', 'cl', 'gcc', 'clang')
    '資料庫'         = @('sqlite3', 'psql', 'mysql', 'redis-cli')
    '容器與雲端'     = @('docker', 'podman', 'wsl', 'kubectl', 'terraform', 'gh', 'aws', 'gcloud', 'az')
    'AI CLI'         = @('claude', 'codex', 'gemini')
    'Lint 與格式化'  = @('ruff', 'mypy', 'pyright', 'eslint', 'prettier', 'tsc', 'biome')
}

# wsl 與 cl 的 --version 行為不同，用專屬參數
$VERSION_ARGS = @{
    'wsl'   = '--version'
    'java'  = '-version'
    'javac' = '-version'
    'go'    = 'version'
    'cl'    = ''
}

function Get-ToolVersion {
    param([string]$Name, [string]$Path)

    $versionArg = '--version'
    if ($VERSION_ARGS.ContainsKey($Name)) {
        $versionArg = $VERSION_ARGS[$Name]
    }

    $output = $null
    if ($versionArg -eq '') {
        $output = & $Path 2>&1 | Select-Object -First 1
    }
    else {
        $output = & $Path $versionArg 2>&1 | Select-Object -First 1
    }

    if ($null -eq $output) {
        return '版本不明'
    }
    return ($output.ToString() -replace '\0', '').Trim()
}

Write-Output '# 環境掃描報告'
Write-Output ''
Write-Output ('掃描時間：' + (Get-Date -Format 'yyyy-MM-dd HH:mm:ss'))
Write-Output ''

# 系統
$os = Get-CimInstance Win32_OperatingSystem
$cpu = Get-CimInstance Win32_Processor | Select-Object -First 1
$gpuList = Get-CimInstance Win32_VideoController
$disk = Get-PSDrive -Name (Get-Location).Drive.Name

Write-Output '## 系統'
Write-Output ''
Write-Output ('- 作業系統：' + $os.Caption + ' ' + $os.Version + ' build ' + $os.BuildNumber)
Write-Output ('- 架構：' + $os.OSArchitecture)
Write-Output ('- PowerShell：' + $PSVersionTable.PSVersion.ToString())
Write-Output ('- CPU：' + $cpu.Name.Trim() + '，' + $cpu.NumberOfLogicalProcessors + ' 執行緒')
Write-Output ('- RAM：' + [math]::Round($os.TotalVisibleMemorySize / 1MB, 1) + ' GB')
Write-Output ('- 工作磁碟剩餘：' + [math]::Round($disk.Free / 1GB, 1) + ' GB')
for ($i = 0; $i -lt $gpuList.Count; $i++) {
    Write-Output ('- GPU：' + $gpuList[$i].Name)
}
Write-Output ''

# 工具
foreach ($group in $TOOL_GROUPS.Keys) {
    Write-Output ('## ' + $group)
    Write-Output ''
    Write-Output '| 工具 | 版本 | 路徑 |'
    Write-Output '| --- | --- | --- |'

    $names = $TOOL_GROUPS[$group]
    for ($i = 0; $i -lt $names.Count; $i++) {
        $name = $names[$i]
        $found = @(Get-Command $name -All -CommandType Application)

        if ($found.Count -eq 0) {
            Write-Output ('| ' + $name + ' | 未安裝 | - |')
            continue
        }

        $first = $found[0].Source
        $note = ''
        if ($first -like '*\WindowsApps\*') {
            $note = '（商店別名，非實際安裝）'
        }

        $version = Get-ToolVersion -Name $name -Path $first
        Write-Output ('| ' + $name + ' | ' + $version + ' | ' + $first + $note + ' |')

        for ($j = 1; $j -lt $found.Count; $j++) {
            Write-Output ('| ' + $name + '（重複） | - | ' + $found[$j].Source + ' |')
        }
    }
    Write-Output ''
}

# git 簽章設定
$gpgsign = git config --get commit.gpgsign
if ($null -eq $gpgsign) {
    $gpgsign = '未設定'
}
Write-Output '## git 設定'
Write-Output ''
Write-Output ('- commit.gpgsign：' + $gpgsign)
Write-Output ''

# PATH
Write-Output '## PATH'
Write-Output ''
$seen = @{}
$entries = $env:PATH -split ';'
for ($i = 0; $i -lt $entries.Count; $i++) {
    $entry = $entries[$i]
    if ($entry -eq '') {
        continue
    }

    $flag = ''
    if (-not (Test-Path -LiteralPath $entry)) {
        $flag = '（目錄不存在）'
    }

    $key = $entry.TrimEnd('\').ToLower()
    if ($seen.ContainsKey($key)) {
        $flag = $flag + '（重複）'
    }
    else {
        $seen[$key] = $true
    }

    Write-Output ('- ' + $entry + $flag)
}
