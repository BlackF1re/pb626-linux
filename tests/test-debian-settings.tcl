# GUI smoke test, no real privileged calls or host system changes.
rename exec real_exec
proc exec {args} {
    if {[lindex $args 0] eq "/usr/bin/timeout"} {set args [lrange $args 4 end]}
    if {[lindex $args 0] eq "/usr/bin/doas"} {
        switch [lindex $args 2] {
            desktop-status {return "PB626_BUTTONS=pages\nPB626_EPD_GRAY_PROFILE=photo\nPB626_EPD_TONE=cie-lstar\nPB626_EPD_GAMMA=1.2\nPB626_UI_DPI=144\nPB626_PANEL_SIZE=56\nPB626_TITLEBAR_SIZE=48\nPB626_TASKBAR=1\nPB626_TASKBAR_SIZE=56"}
            desktop-display - desktop-buttons - desktop-idle - desktop-hold - desktop-dpi - desktop-appearance - desktop-taskbar {
                set ::lastSave [lrange $args 2 end-1]
                return ""
            }
            light-status {return "1 37"}
            power-gestures-status {return "deep light 450"}
            idle-policy-status {return "40 2 0 10 0 120 2 6 10 30 120"}
            idle-network-status {return "1"}
            power-gestures - idle-policy - idle-network - light-level {
                set ::lastSave [lrange $args 2 end-1]
                return ""
            }
            led-status {return "on"}
            button-bindings-status {return "Left none none Right none none Home recent-apps none Menu refresh none"}
            battery-status {return "10 3"}
            sd-status {return "No external SD card detected"}
            default {error "unexpected privileged operation"}
        }
    }
    if {[lindex $args 0] eq "timedatectl" && [lindex $args 1] eq "list-timezones"} {return "Etc/UTC\nEurope/Berlin"}
    return ""
}
# Fail the process instead of opening a modal error dialog on CI.
proc bgerror {msg} {puts stderr $msg; exit 1}
if {[catch {source display/pb626-debian-settings; update} msg]} {
    puts stderr $::errorInfo
    exit 1
}
if {$::displayOnly} {
    if {[.tabs tabs] ne ".tabs.display" || [winfo exists .tabs.display.canvas.body.brightness] ||
        [winfo exists .tabs.display.canvas.body.dpi] || ![winfo exists .tabs.display.canvas.body.gray] ||
        $::gray ne "photo" || $::tone ne "cie-lstar" || $::gamma ne "1.2"} {error "Renderer-only settings separation failed"}
    desktopApply display
    if {[lindex $::lastSave 0] ne "desktop-display" || !$::restartNeeded} {error "Renderer setting not saved"}
} else {
    if {[llength [.tabs tabs]] != 4 || [winfo exists .tabs.display]} {error "Unexpected board tabs"}
    foreach widget {.tabs.net.canvas.body.radio .tabs.power.canvas.body.manual .tabs.power.canvas.body.manualDeep .tabs.power.canvas.body.reboot .tabs.power.canvas.body.battery .tabs.power.canvas.body.cpu .tabs.power.canvas.body.inactivity .tabs.system.canvas.body.dpi .tabs.system.canvas.body.storage .tabs.system.canvas.body.timeSection .tabs.system.canvas.body.offimage} {
        if {[winfo exists $widget]} {error "Duplicated DE-owned setting: $widget"}
    }
    if {$::buttons ne "pages"} {error "Physical button settings not restored"}
    set ::holdMs 750
    desktopApply hold
    if {$::lastSave ne {desktop-hold 750}} {error "Hold duration not saved"}
    buttonSettings
    setBindingKey Right
    if {[.bindings.short.select cget -textvariable] ne "::bindAction(3)"} {error "Wrong gesture target"}
    set ::bindAction(3) Page_Down
    setBindingKey Left
    if {$::bindAction(0) ne "Left" || $::bindAction(3) ne "Page_Down"} {error "Gesture state lost"}
    destroy .bindings
    set cap [touchCapability "Touch mode: dependent\nMax number of touches: 5\nTouch mode: direct\nMax number of touches: 2"]
    if {![string match {*2 simultaneous contacts*} $cap]} {error "Direct touch count wrong"}
}
wm geometry . 640x480
update
foreach widget {.footer.restart .footer.close} {
    if {![winfo ismapped $widget] || [winfo rooty $widget]+[winfo height $widget]>[winfo rooty .]+[winfo height .]} {
        error "Global action clipped: $widget"
    }
}
if {[winfo screenwidth .]<=1024 && [tk scaling]>1.7} {error "Settings scaling must remain recoverable"}
set canvas [.tabs select].canvas
if {![winfo ismapped $canvas] || [winfo height $canvas]<64} {error "Scroll viewport unavailable"}
set manyChoices {}
for {set i 0} {$i < 80} {incr i} {lappend manyChoices "Choice $i"}
set ::choiceTest [lindex $manyChoices end]
choiceDialog . "Long list" ::choiceTest $manyChoices ""
update
if {![winfo ismapped .picker.body.scroll] || [winfo height .picker] > [winfo vrootheight .]-64} {error "Long list clipped"}
if {[lindex [.picker.body.list yview] 1]<0.99} {error "Current choice hidden"}
destroy .picker
puts "Hardware-only settings, persistent values and compact layout: OK"
destroy .
exit 0
