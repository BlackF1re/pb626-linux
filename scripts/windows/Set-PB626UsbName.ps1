#Requires -Version 5.1
[CmdletBinding(SupportsShouldProcess)]
param()
$ErrorActionPreference = 'Stop'

$devices = @(Get-PnpDevice -PresentOnly -Class Net | Where-Object {
    $_.InstanceId -match '^USB\\VID_0525&PID_A4AA&MI_00\\'
})
if ($devices.Count -ne 1) {
    throw 'Connect exactly one PocketBook in USB Tethering mode.'
}
$id = $devices[0].InstanceId
$parent = (Get-PnpDeviceProperty -InstanceId $id -KeyName DEVPKEY_Device_Parent).Data
if ($parent -notmatch '^USB\\VID_0525&PID_A4AA\\PB626TETHER$') {
    throw 'The USB network interface is not attached to a PocketBook tethering gadget.'
}
$deviceName = (Get-PnpDeviceProperty -InstanceId $parent -KeyName DEVPKEY_Device_BusReportedDeviceDesc).Data
if ($deviceName -notmatch '\A[a-zA-Z0-9][a-zA-Z0-9.-]{0,63}\z') {
    throw 'The PocketBook did not supply a hostname. Check its USB mode and firmware.'
}
$adapters = @(Get-NetAdapter -IncludeHidden)
$matching = @($adapters | Where-Object PnPDeviceID -eq $id)
if ($matching.Count -ne 1) { throw 'Windows has not finished creating the PocketBook network adapter.' }
$adapter = $matching[0]
if ($adapter.Name -cne $deviceName) {
    if ($adapters | Where-Object { $_.Name -eq $deviceName -and $_.PnPDeviceID -ne $id }) {
        throw "Another Windows network adapter already uses '$deviceName'."
    }
    if (!$PSCmdlet.ShouldProcess($adapter.Name, "Rename network adapter to '$deviceName'")) { return }
    $identity = [Security.Principal.WindowsIdentity]::GetCurrent()
    $principal = [Security.Principal.WindowsPrincipal]::new($identity)
    if (!$principal.IsInRole([Security.Principal.WindowsBuiltInRole]::Administrator)) {
        throw 'Run this script from an Administrator PowerShell or use option 10 in PB626.cmd.'
    }
    Rename-NetAdapter -InputObject $adapter -NewName $deviceName -Confirm:$false -ErrorAction Stop
}
$renamed = Get-NetAdapter -IncludeHidden | Where-Object PnPDeviceID -eq $id
if ($renamed.Name -cne $deviceName) { throw 'Windows did not apply the PocketBook hostname.' }
$renamed | Select-Object Name, InterfaceDescription, Status
