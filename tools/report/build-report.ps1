# Generate a file:// report with the actual numbers embedded for offline viewing.
[CmdletBinding()]
param([Parameter(Mandatory=$true)][string]$DataDir,[string]$OutputDir=$DataDir,[string]$ExtraDir)
$ErrorActionPreference='Stop'
$folder=(Resolve-Path -LiteralPath $DataDir).Path

if(!(Test-Path -LiteralPath $OutputDir -PathType Container)){throw "Missing output directory: $OutputDir"}
$destination=(Resolve-Path -LiteralPath $OutputDir).Path
function Read-Study([string]$folder,[bool]$extra){
    $prefix=if($extra){'新增样本/'}else{''}
    $filesToCopy=[Collections.Generic.List[string]]::new()
    $rows=@(Import-Csv -LiteralPath (Join-Path $folder 'comparison.csv') -Encoding UTF8)
    if($extra){
        $names=@('蜂王','纸杯蛋糕','领带猫','苹果树')
        $codes=@('01-bee','02-cupcake','03-cat','04-orchard')
        $spots=@(@(.46,.325,3),@(.5,.39,2.15),@(.5,.48,2.6),@(.53,.46,2.7))
        $notes=@('放大看眼睛、触角和王冠的转角。留意黑色轮廓在浅黄色边缘是否连贯。','比较糖霜上的小点和杯托的白色条纹。少量孤立色格也可能是刻意保留的装饰。','对照虹膜边缘、胡须和领带的斜纹。检查较细的笔画有多少能在 64 格图纸中辨认。','这是实拍照片。试着把右侧切换为「强制优化」，观察树枝边缘、浅色花朵和草地纹理。')
    }else{
$names=@('黑蝴蝶结','紫围巾','海风少女','铅笔肖像','红发肖像')
$codes=@('01-chibi','02-child','03-moe','04-pepper','05-sintel')
$spots=@(@(.495,.673,2.2),@(.5,.295,3),@(.404,.186,4.35),@(.535,.356,3),@(.514,.464,2.6))
$notes=@('看蝴蝶结外沿和眼下的腮红。开启插画优化后，灰色发丝有了深色边线，眼下的浅粉色也更容易分辨。','先看白色帽子与背景的交界，再放大眼睛。深色边线更容易跟着拼，绿色虹膜里的渐变也变成了几块平色。','比较手臂和提包的边缘。64 格下脸只占很少的格子，切到 128 格能看清更多眼部细节，也请留意发梢的连接。','注意帽檐下方的暗线。64 格的竖向只有 40 格，靠近看眼睛和发丝，再判断是否值得增加用豆量。','这张图的脸部主要靠明暗过渡塑形。试着把右侧切换为「强制优化」，比较头发的边界和鼻梁的阴影。')
    }
$modes=@('adaptive-64-16','auto-64-16','illustration-64-16','auto-128-32')
if($rows.Count -ne 4*$codes.Count){throw "Expected $($codes.Count*4) measured rows in $folder, got $($rows.Count)"}
function Get-InputFile([string]$Relative){
    $path=Join-Path $folder $Relative
    if(!(Test-Path -LiteralPath $path -PathType Leaf)){throw "Missing $Relative"}
    $filesToCopy.Add($Relative)
    return $path
}
foreach($item in 'comparison.csv','overview-01.png','overview-02.png'){$null=Get-InputFile $item}
$samples=for($i=0;$i -lt $codes.Count;$i++){
    $base=$codes[$i]+'/'
    $list=@($rows|Where-Object{[IO.Path]::GetFileNameWithoutExtension($_.file) -eq $codes[$i]})
    if($list.Count -ne 4){throw "Missing measurements for $base"}
    $first=$list[0]
    $img='original'+[IO.Path]::GetExtension($first.file)
    $hash=(Get-FileHash -LiteralPath (Get-InputFile ($base+$img)) -Algorithm SHA256).Hash
    $source=Get-Content -LiteralPath (Get-InputFile ($base+'credits.txt')) -Encoding UTF8
    if($source[1] -ne $first.author -or $source[2] -ne $first.license -or $source[4] -ne $first.source_url -or $source[4] -notmatch '^https?://' -or $source[3] -notmatch '^https?://'){throw "Provenance mismatch: $base"}
    foreach($name in 'comparison.png','beads-128-32.png','window-beads.png','window-flat.png','window-split.png'){
       $null=Get-InputFile ($base+$name)
    }
    if(Test-Path -LiteralPath (Join-Path $folder ($base+'window-auto64.png'))){$null=Get-InputFile ($base+'window-auto64.png')}
    $result=foreach($mode in $modes){
       $row=@($list | Where-Object mode -eq $mode)
       if($row.Count -ne 1 -or $row[0].sha256 -ne $hash){throw "Invalid measurement for $base$mode"}
       $r=$row[0]
       $null=Get-InputFile ($base+$mode+'.png')
       foreach($key in 'illustration_recommended','illustration_applied','mask_changed_vs_off'){if($r.$key -notmatch '^[01]$'){throw "Invalid $key"}}
       [ordered]@{w=[int]$r.width;h=[int]$r.height;beads=[int]$r.beads;colors=[int]$r.colors;rmse=[double]$r.cell_rgb_rmse;single=[int]$r.isolated_8;ms=[double]$r.generate_ms;recommend=[int]$r.illustration_recommended;applied=[int]$r.illustration_applied;mask=[int]$r.mask_changed_vs_off;warning=$r.background_note}
    }
    [ordered]@{name=$names[$i];title=$source[0];author=$first.author;base=($prefix+$base);group=$prefix;original=$img;url=$first.source_url;terms=$source[3];license=$first.license;w=[int]$first.source_width;h=[int]$first.source_height;dw=[int]$first.decoded_width;dh=[int]$first.decoded_height;target=$spots[$i];note=$notes[$i];rows=@($result)}
}
    # Keep the original licence, sidecar and CSV with the file:// report. Never recurse through unknown directories.
    $target=if($extra){Join-Path $destination '新增样本'}else{$destination}
    if($target -ne $folder){
        foreach($file in $filesToCopy){
            $path=Join-Path $target $file
            $sub=Split-Path -Parent $path
            if(!(Test-Path -LiteralPath $sub -PathType Container)){New-Item -Path $sub -ItemType Directory -Force | Out-Null}
            Copy-Item -LiteralPath (Join-Path $folder $file) -Destination $path -Force
        }
    }
    return $samples
}
$samples=@(Read-Study $folder $false)
if($ExtraDir){
    $additional=(Resolve-Path -LiteralPath $ExtraDir).Path
    $samples+=@(Read-Study $additional $true)
}
$embedded=($samples|ConvertTo-Json -Depth 7 -Compress -EscapeHandling EscapeHtml)
if(!(Test-Path -LiteralPath $OutputDir -PathType Container)){throw "Missing output directory: $OutputDir"}
$page=[IO.File]::ReadAllText((Join-Path $PSScriptRoot 'index.html'))
$markup=[regex]'(?s)(<script type="application/json" id="measurements">).*?(</script>)'
if(!$markup.IsMatch($page)){throw 'Missing measurements block in index.html'}
$page=$markup.Replace($page,{param($m) $m.Groups[1].Value+$embedded+$m.Groups[2].Value})
[IO.File]::WriteAllText((Join-Path $OutputDir 'index.html'),$page,[Text.UTF8Encoding]::new($false))
Write-Output "Offline comparison built for $($samples.Count) samples in $OutputDir"

