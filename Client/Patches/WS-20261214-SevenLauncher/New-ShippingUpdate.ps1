#requires -Version 7.2
[CmdletBinding()]
param(
    [Parameter(Mandatory)][string]$File,
    [Parameter(Mandatory)][uri]$BaseUrl,
    [Parameter(Mandatory)][string]$OutputDirectory
)
$ErrorActionPreference='Stop'
$name='MMOGame-Win64-Shipping.exe'
if ([IO.Path]::GetFileName($File) -cne $name) { throw "Expected $name" }
if (!$BaseUrl.IsAbsoluteUri -or $BaseUrl.Scheme -notin 'http','https' -or $BaseUrl.Query -or $BaseUrl.Fragment -or $BaseUrl.UserInfo -or $BaseUrl.AbsoluteUri.Contains('|')) { throw 'Use an HTTP(S) directory URL without credentials, query or fragment.' }
$base=$BaseUrl.AbsoluteUri.TrimEnd('/')
if(Test-Path -LiteralPath $OutputDirectory){throw 'Select a new output directory.'}
$key=[Security.Cryptography.CngKey]::Open('CQYH.Player.Shipping.P256.v1',[Security.Cryptography.CngProvider]::MicrosoftSoftwareKeyStorageProvider)
$ec=[Security.Cryptography.ECDsaCng]::new($key)
try {
    if([Convert]::ToBase64String($ec.ExportSubjectPublicKeyInfo()) -cne 'MFkwEwYHKoZIzj0CAQYIKoZIzj0DAQcDQgAEg9e5OCQduahFu/fGOydi//jFU7EdojI5k4DoOwRpSje5CqYkpPaEj5k+xDvADmWv9oYgyrB7+MOmu3c9ORGp9Q=='){throw 'Wrong publisher key.'}
    $fs=[IO.File]::OpenRead((Resolve-Path -LiteralPath $File).Path)
    try{
        $pe=[System.Reflection.PortableExecutable.PEReader]::new($fs,[System.Reflection.PortableExecutable.PEStreamOptions]::LeaveOpen)
        try{
            $hdr=$pe.PEHeaders
            if($hdr.CoffHeader.Machine -ne 'Amd64' -or ($hdr.CoffHeader.Characteristics -band 0x2000) -or $hdr.PEHeader.Magic -ne 'PE32Plus' -or $hdr.PEHeader.Subsystem -ne 'WindowsGui' -or $pe.HasMetadata){throw 'Expected a native Win64 GUI executable.'}
        }finally{$pe.Dispose()}
        $fs.Position=0
        $hash=[Convert]::ToHexString([Security.Cryptography.SHA256]::HashData($fs))
        $msg=[Text.Encoding]::ASCII.GetBytes("CQYH/Shipping/win-x64/v1/$hash")
        $sig=$ec.SignData($msg,[Security.Cryptography.HashAlgorithmName]::SHA256,[Security.Cryptography.DSASignatureFormat]::IeeeP1363FixedFieldConcatenation)
        if($sig.Length -ne 64 -or !$ec.VerifyData($msg,$sig,[Security.Cryptography.HashAlgorithmName]::SHA256)){throw 'Signing failed.'}
        $out=New-Item -ItemType Directory -Path $OutputDirectory
        $folder=(New-Item -ItemType Directory -Path (Join-Path $out.FullName 'upload')).FullName
        $fs.Position=0
        $copy=[IO.File]::Open((Join-Path $folder $name),[IO.FileMode]::CreateNew,[IO.FileAccess]::Write)
        try{$fs.CopyTo($copy)}finally{$copy.Dispose()}
    }finally{$fs.Dispose()}
    if((Get-FileHash -LiteralPath "$folder/$name").Hash -cne $hash){throw 'Output hash mismatch.'}
    [IO.File]::WriteAllBytes("$folder/$name.sig",$sig)
    $rows=@('[更新列表]')
    foreach($entry in @("$name.sig",$name)){
        $md5=(Get-FileHash -LiteralPath (Join-Path $folder $entry) -Algorithm MD5).Hash
        $rows+="$base/$entry|Binaries/Win64|$entry|$md5"
    }
    $rows|Set-Content -Encoding utf8 -LiteralPath (Join-Path $out.FullName '更新列表片段.txt')
    "Verified SHA256 $hash"
    "Prepared $folder locally. Nothing was uploaded."
}finally{$ec.Dispose();$key.Dispose()}
