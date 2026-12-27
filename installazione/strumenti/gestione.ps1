# Installa e toglie i cavi audio di AudioLoopBack. Lo avviano Installa.cmd e Togli.cmd.
# -Prova serve solo alla compilazione su GitHub: salta i controlli e le domande.
param([ValidateSet('installa', 'togli')][string]$Azione, [switch]$Prova)
$ErrorActionPreference = 'Stop'
$HWID = 'ROOT\AudioLoopBack'
$SOGGETTO = 'CN=AudioLoopBack prova'
$ARCHIVI = 'Cert:\LocalMachine\Root', 'Cert:\LocalMachine\TrustedPublisher'
$Cartella = Split-Path $PSScriptRoot
$Driver = Join-Path $Cartella 'driver'

function Fine([int]$codice) {
    try { Stop-Transcript | Out-Null } catch { }
    if (-not $Prova) { Write-Host; Read-Host 'Premi Invio per chiudere' | Out-Null }
    exit $codice
}
function Errore($testo) { Write-Host; Write-Host $testo -ForegroundColor Red }

function Dispositivi {
    @(Get-PnpDevice -Class MEDIA -ErrorAction SilentlyContinue | Where-Object { $_.HardwareID -contains $HWID })
}
function PacchettiInstallati {
    @(Get-ChildItem "$env:windir\INF\oem*.inf" -ErrorAction SilentlyContinue |
        Where-Object { [IO.File]::ReadAllText($_.FullName) -match 'ROOT\\AudioLoopBack' } | ForEach-Object Name)
}
function Certificati { @($ARCHIVI | ForEach-Object { Get-ChildItem $_ } | Where-Object Subject -eq $SOGGETTO) }

function ModalitaTest {
    (Get-ItemProperty 'HKLM:\SYSTEM\CurrentControlSet\Control').SystemStartOptions -match '\bTESTSIGNING\b'
}
function SecureBootAcceso {
    $s = Get-ItemProperty 'HKLM:\SYSTEM\CurrentControlSet\Control\SecureBoot\State' -ErrorAction SilentlyContinue
    [bool]($s -and $s.UEFISecureBootEnabled -eq 1)
}

# Toglie dispositivo, driver, servizio e certificati. Restituisce $true se non resta niente.
# $Riavvio diventa vero se un programma stava usando i cavi: Windows finisce al riavvio.
$Riavvio = $false
function Pulisci {
    foreach ($d in Dispositivi) {
        Write-Host "Tolgo il dispositivo $($d.InstanceId)"
        pnputil /remove-device "$($d.InstanceId)" | Out-Host
        if ($LASTEXITCODE -in 3010, 1641) { $script:Riavvio = $true }
    }
    foreach ($p in PacchettiInstallati) {
        Write-Host "Tolgo il driver $p"
        pnputil /delete-driver $p /uninstall /force | Out-Host
        if ($LASTEXITCODE -in 3010, 1641) { $script:Riavvio = $true }
    }
    if (Get-Service AudioLoopBack -ErrorAction SilentlyContinue) { sc.exe delete AudioLoopBack | Out-Host }
    if (Get-Service AudioLoopBack -ErrorAction SilentlyContinue) { $script:Riavvio = $true }
    foreach ($c in Certificati) { Remove-Item $c.PSPath }
    (Dispositivi).Count + (PacchettiInstallati).Count + (Certificati).Count -eq 0
}

$codiceCS = @'
using System;
using System.ComponentModel;
using System.Runtime.InteropServices;
using System.Text;
public static class CavoSetup {
    [StructLayout(LayoutKind.Sequential)] struct Dati { public int cb; public Guid classe; public uint inst; public IntPtr r; }
    [DllImport("setupapi.dll", SetLastError = true)] static extern IntPtr SetupDiCreateDeviceInfoList(ref Guid classe, IntPtr finestra);
    [DllImport("setupapi.dll", SetLastError = true, CharSet = CharSet.Unicode)] static extern bool SetupDiCreateDeviceInfoW(IntPtr l, string nome, ref Guid classe, string descr, IntPtr finestra, uint flag, ref Dati d);
    [DllImport("setupapi.dll", SetLastError = true, CharSet = CharSet.Unicode)] static extern bool SetupDiSetDeviceRegistryPropertyW(IntPtr l, ref Dati d, uint prop, byte[] b, uint n);
    [DllImport("setupapi.dll", SetLastError = true)] static extern bool SetupDiCallClassInstaller(uint f, IntPtr l, ref Dati d);
    [DllImport("setupapi.dll", SetLastError = true)] static extern bool SetupDiDestroyDeviceInfoList(IntPtr l);
    [DllImport("newdev.dll", SetLastError = true, CharSet = CharSet.Unicode)] static extern bool UpdateDriverForPlugAndPlayDevicesW(IntPtr finestra, string hwid, string inf, uint flag, out bool riavvio);
    static void Se(bool bene, string dove) { if (!bene) { int e = Marshal.GetLastWin32Error(); throw new Exception(dove + ": " + new Win32Exception(e).Message + " (0x" + e.ToString("X8") + ")"); } }
    // Crea il dispositivo finto e gli assegna il driver. Vero se serve riavviare.
    public static bool Installa(string hwid, string inf) {
        Guid media = new Guid("4d36e96c-e325-11ce-bfc1-08002be10318");
        IntPtr l = SetupDiCreateDeviceInfoList(ref media, IntPtr.Zero);
        Se(l != new IntPtr(-1), "elenco dispositivi");
        try {
            Dati d = new Dati(); d.cb = Marshal.SizeOf(typeof(Dati));
            Se(SetupDiCreateDeviceInfoW(l, "MEDIA", ref media, null, IntPtr.Zero, 1, ref d), "creazione dispositivo");
            byte[] id = Encoding.Unicode.GetBytes(hwid + "\0\0");
            Se(SetupDiSetDeviceRegistryPropertyW(l, ref d, 1, id, (uint)id.Length), "identificativo");
            Se(SetupDiCallClassInstaller(0x19, l, ref d), "registrazione dispositivo");
        } finally { SetupDiDestroyDeviceInfoList(l); }
        bool riavvio;
        Se(UpdateDriverForPlugAndPlayDevicesW(IntPtr.Zero, hwid, inf, 1 | 4, out riavvio), "installazione driver");
        return riavvio;
    }
}
'@

# ------------------------------------------------------------------ amministratore
$io = [Security.Principal.WindowsPrincipal][Security.Principal.WindowsIdentity]::GetCurrent()
if (-not $io.IsInRole([Security.Principal.WindowsBuiltInRole]::Administrator)) {
    try { Start-Process powershell.exe -Verb RunAs -ArgumentList "-NoProfile -ExecutionPolicy Bypass -File `"$PSCommandPath`" $Azione" }
    catch { Errore 'Servono i permessi di amministratore: non ho cambiato niente.'; Fine 1 }
    exit 0
}
try { Start-Transcript (Join-Path $Cartella 'registro.txt') -Append | Out-Null } catch { }

try {
    if ($Azione -eq 'togli') {
        Write-Host 'AudioLoopBack: tolgo i cavi audio'
        Write-Host
        if (-not $Prova) { Read-Host 'Chiudi i programmi che usano i cavi, poi premi Invio' | Out-Null }
        if (Pulisci) {
            Write-Host; Write-Host 'Fatto: cavi, driver e certificato tolti.' -ForegroundColor Green
            if ($Riavvio) { Write-Host 'Un programma stava usando i cavi: riavvia il PC per finire.' -ForegroundColor Yellow }
            Write-Host 'Se non ti serve ad altro, spegni la modalità test: vedi LEGGIMI.txt, "Tornare come prima".'
            Fine 0
        }
        Errore 'Qualcosa è rimasto. Riavvia il PC e apri di nuovo Togli.cmd.'
        Fine 2
    }

    # -------------------------------------------------------------- controlli: qui non si cambia niente
    Write-Host 'AudioLoopBack: installo due cavi audio virtuali'
    Write-Host
    $no = @()
    if (-not [Environment]::Is64BitOperatingSystem -or $env:PROCESSOR_ARCHITECTURE -ne 'AMD64') { $no += 'Serve Windows a 64 bit (x64).' }
    if ([Environment]::OSVersion.Version.Build -lt 19041) { $no += 'Serve Windows 10 versione 2004 o successiva.' }
    if (SecureBootAcceso) { $no += 'Secure Boot è acceso: va spento dal BIOS.' }
    if (-not (ModalitaTest)) { $no += 'La modalità test di Windows è spenta (oppure manca il riavvio).' }
    foreach ($f in 'AudioLoopBack.sys', 'AudioLoopBack.inf', 'AudioLoopBack.cat', 'AudioLoopBack.cer') {
        if (-not (Test-Path (Join-Path $Driver $f))) { $no += "Manca il file driver\$f`: estrai di nuovo tutto lo zip." }
    }
    if ($no.Count -and -not $Prova) {
        Errore 'Non posso installare:'
        $no | ForEach-Object { Write-Host "  - $_" }
        Write-Host; Write-Host 'Non ho cambiato niente. I passi sono in LEGGIMI.txt, "Prima di installare".'
        Fine 3
    }
    $cer = New-Object Security.Cryptography.X509Certificates.X509Certificate2 (Join-Path $Driver 'AudioLoopBack.cer')
    foreach ($f in 'AudioLoopBack.sys', 'AudioLoopBack.cat') {
        $s = Get-AuthenticodeSignature (Join-Path $Driver $f)
        if ($cer.Subject -ne $SOGGETTO -or -not $s.SignerCertificate -or $s.SignerCertificate.Thumbprint -ne $cer.Thumbprint -or $s.Status -eq 'HashMismatch') {
            Errore "Il file $f non corrisponde alla firma: scarica di nuovo lo zip. Non ho cambiato niente."
            Fine 3
        }
    }
    if (-not $Prova) {
        Write-Host 'È un driver di prova: può dare schermata blu. Salva i lavori aperti.' -ForegroundColor Yellow
        if ((Read-Host 'Scrivi SI per continuare').Trim() -notmatch '^s[iì]$') { Write-Host 'Annullato: non ho cambiato niente.'; Fine 0 }
        try { Checkpoint-Computer -Description 'Prima di AudioLoopBack' -RestorePointType DEVICE_DRIVER_INSTALL -WarningAction Stop; Write-Host 'Punto di ripristino creato.' }
        catch { Write-Host "Punto di ripristino non creato: $($_.Exception.Message)" -ForegroundColor Yellow
                if ((Read-Host 'Scrivi SI per continuare senza').Trim() -notmatch '^s[iì]$') { Write-Host 'Annullato: non ho cambiato niente.'; Fine 0 } }
    }

    # -------------------------------------------------------------- installazione
    if ((Dispositivi).Count + (PacchettiInstallati).Count + (Certificati).Count) {
        Write-Host 'Tolgo prima la versione già installata.'
        if (-not (Pulisci)) { Errore 'Non riesco a togliere la versione di prima. Riavvia il PC e riprova.'; Fine 2 }
        if ($Riavvio) { Errore 'Un programma stava usando i cavi. Riavvia il PC, poi apri di nuovo Installa.cmd.'; Fine 6 }
    }
    if (Get-Service AudioLoopBack -ErrorAction SilentlyContinue) { Errore 'La versione di prima finisce di togliersi al riavvio. Riavvia il PC, poi apri di nuovo Installa.cmd.'; Fine 6 }
    foreach ($a in $ARCHIVI) { Import-Certificate (Join-Path $Driver 'AudioLoopBack.cer') -CertStoreLocation $a | Out-Null }
    Add-Type -TypeDefinition $codiceCS
    $serveRiavvio = [CavoSetup]::Installa($HWID, (Join-Path $Driver 'AudioLoopBack.inf'))
    Start-Sleep 3
    $d = Dispositivi | Select-Object -First 1
    $problema = if ($d) { [int]$d.Problem } else { -1 }
    Write-Host "Dispositivo: $($d.InstanceId), stato $($d.Status), codice $problema"
    if ($Prova) { Fine 0 }
    if ($serveRiavvio -or $problema -eq 14) {
        Write-Host; Write-Host 'Installato: riavvia il PC per finire.' -ForegroundColor Green
        Fine 0
    }
    if ($problema -ne 0) {
        Errore "Windows non ha fatto partire il driver (codice $problema). Rimetto tutto come prima."
        if (Pulisci) { Write-Host 'Tolto tutto.' } else { Write-Host 'Riavvia il PC e apri Togli.cmd.' }
        Fine 4
    }
    Get-PnpDevice -Class AudioEndpoint -Status OK -ErrorAction SilentlyContinue | Where-Object FriendlyName -match 'AudioLoopBack' | ForEach-Object { Write-Host "  $($_.FriendlyName)" }
    Write-Host; Write-Host 'Fatto: Cavo 1 e Cavo 2 sono pronti.' -ForegroundColor Green
    Write-Host 'Controlla che Windows non abbia scelto un cavo come uscita predefinita: Impostazioni, Sistema, Audio.'
    Fine 0
}
catch {
    Errore "Errore: $($_.Exception.Message)"
    if ($Azione -eq 'installa') {
        Write-Host 'Rimetto tutto come prima.'
        try { if (Pulisci) { Write-Host 'Tolto tutto.' } else { Write-Host 'Riavvia il PC e apri Togli.cmd.' } } catch { Write-Host 'Riavvia il PC e apri Togli.cmd.' }
    }
    Fine 5
}
