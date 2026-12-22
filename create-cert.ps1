# Tạo chứng chỉ tự ký để ký LTAKey, chỉ cần chạy một lần trên máy đóng gói.
# Khoá riêng nằm trong kho chứng chỉ của tài khoản Windows này, không bao giờ đưa vào kho mã.
$ErrorActionPreference = 'Stop'
$cert = Get-ChildItem Cert:\CurrentUser\My -CodeSigningCert |
    Where-Object { $_.Subject -eq 'CN=letuananh' -and $_.HasPrivateKey -and $_.NotAfter -gt (Get-Date) } | Select-Object -First 1
if (-not $cert) {
    $cert = New-SelfSignedCertificate -Type CodeSigningCert -Subject 'CN=letuananh' -FriendlyName 'LTAKey code signing' `
        -CertStoreLocation Cert:\CurrentUser\My -KeyAlgorithm RSA -KeyLength 3072 -HashAlgorithm SHA256 `
        -KeyExportPolicy Exportable -NotAfter (Get-Date).AddYears(10)
}
"$($cert.Subject)  $($cert.Thumbprint)  $($cert.NotAfter.ToString('yyyy-MM-dd'))"
