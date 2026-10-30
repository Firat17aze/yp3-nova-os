<#
SL6801 USB ENUMERATION diagnostic - PnP only. Opens no device, sends no SCSI/USB
command, writes nothing. It only reads the Windows PnP device list.

  powershell -ExecutionPolicy Bypass -File tools\sl_usb_enum.ps1            # watch 120 s
  powershell -ExecutionPolicy Bypass -File tools\sl_usb_enum.ps1 -Seconds 300
  powershell -ExecutionPolicy Bypass -File tools\sl_usb_enum.ps1 -Once      # current state only

Watch mode takes a baseline, then prints every device that appears, disappears or
changes status (including "Unknown USB Device", problem code 43/28/10), and a state
for the SL6801:
  NORMAL_STORAGE  301A:2801 (SMTLINK CARDREADER, FIRM running, "Carregar e transferir")
  ROM_OR_UPDATE   any other 301A PID (2800 = ROM bootloader "SMTLINK DEVICE 2.00")
  ENUM_FAILURE    a new device in error / VID_0000 descriptor failure
  UNKNOWN_NEW     a new non-301A USB device appeared (possible other VID/PID, check it)
  NO_ENUMERATION  nothing new: cable unplugged, "Somente carregar", or no data lines
#>
param([int]$Seconds = 120, [switch]$Once)

function Snap {
    $h = @{}
    Get-PnpDevice -PresentOnly -ErrorAction SilentlyContinue |
        Where-Object { $_.InstanceId -match '^(USB|USBSTOR|SCSI|WPDBUSENUM|HID)\\' -or $_.InstanceId -match 'VID_301A' } |
        ForEach-Object { $h[$_.InstanceId] = $_ }
    $h
}

function Detail($d) {
    $hw = (Get-PnpDeviceProperty -InstanceId $d.InstanceId -KeyName DEVPKEY_Device_HardwareIds -ErrorAction SilentlyContinue).Data
    $cp = (Get-PnpDeviceProperty -InstanceId $d.InstanceId -KeyName DEVPKEY_Device_CompatibleIds -ErrorAction SilentlyContinue).Data
    $pc = (Get-PnpDeviceProperty -InstanceId $d.InstanceId -KeyName DEVPKEY_Device_ProblemCode -ErrorAction SilentlyContinue).Data
    "    id=$($d.InstanceId)`n    name='$($d.FriendlyName)' class=$($d.Class) status=$($d.Status) problem=$pc" +
        "`n    hw=$(@($hw)[0..1] -join ' | ')`n    compat=$(@($cp)[0..2] -join ' | ')"
}

function Classify($all, $new) {
    $sl = @($all.Values | Where-Object { $_.InstanceId -match 'VID_301A' })
    # The update mode may reuse PID 2801; its SCSI product string then differs ("CARDREADER" lives in the FIRM).
    $disk = @($all.Values | Where-Object { $_.InstanceId -match '^USBSTOR\\.*VEN_SMTLINK' })
    if ($sl | Where-Object { $_.InstanceId -match 'VID_301A&PID_(?!2801)' }) { return 'ROM_OR_UPDATE' }
    if ($disk | Where-Object { $_.InstanceId -notmatch 'PROD_CARDREADER' }) { return 'ROM_OR_UPDATE' }
    if ($sl | Where-Object { $_.InstanceId -match 'VID_301A&PID_2801' }) { return 'NORMAL_STORAGE' }
    if ($new | Where-Object { $_.Status -ne 'OK' -or $_.InstanceId -match 'VID_0000' }) { return 'ENUM_FAILURE' }
    if ($new | Where-Object { $_.InstanceId -match '^USB\\VID_' }) { return 'UNKNOWN_NEW' }
    'NO_ENUMERATION'
}

$base = Snap
if ($Once) {
    $sl = @($base.Values | Where-Object { $_.InstanceId -match 'VID_301A' -or $_.InstanceId -match 'VEN_SMTLINK' })
    $sl | ForEach-Object { Detail $_ }
    $bad = @($base.Values | Where-Object { $_.Status -ne 'OK' -and $_.InstanceId -match '^USB\\' })
    if ($bad) { "USB devices not OK:"; $bad | ForEach-Object { Detail $_ } }
    "STATE: $(Classify $base $bad)"
    return
}

"Baseline: $($base.Count) USB/storage devices. Watching $Seconds s - connect / act on the MP3 now."
$seen = @{}; $state = ''
$t0 = Get-Date
while (((Get-Date) - $t0).TotalSeconds -lt $Seconds) {
    Start-Sleep -Milliseconds 700
    $cur = Snap
    $ts = '{0,6:N1}s' -f ((Get-Date) - $t0).TotalSeconds
    foreach ($k in $cur.Keys) {
        $d = $cur[$k]
        if (-not $base.ContainsKey($k)) { "$ts ADDED"; Detail $d; $seen[$k] = $d }
        elseif ($base[$k].Status -ne $d.Status) { "$ts STATUS $($base[$k].Status) -> $($d.Status)"; Detail $d; $seen[$k] = $d }
    }
    foreach ($k in $base.Keys) { if (-not $cur.ContainsKey($k)) { "$ts REMOVED $k ('$($base[$k].FriendlyName)')" } }
    $s = Classify $cur @($seen.Values | Where-Object { $cur.ContainsKey($_.InstanceId) })
    if ($s -ne $state) { "$ts STATE: $s"; $state = $s }
    $base = $cur
}
"FINAL STATE: $state"
if ($state -eq 'NO_ENUMERATION') { "  Host saw nothing: unplugged, 'Somente carregar', or a charge-only cable. The MP3 screen tells which." }
