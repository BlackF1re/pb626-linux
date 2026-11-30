# Independent renderer GUI smoke test, without privileged operations.
rename exec real_exec
proc exec {args} {
    if {[lindex $args 0] eq "/usr/bin/timeout"} {set args [lrange $args 4 end]}
    if {[lindex $args 0] ne "/usr/bin/doas"} {error "unexpected command: $args"}
    switch [lindex $args 2] {
        desktop-status {return "PB626_EPD_GRAY_PROFILE=photo\nPB626_EPD_TONE=cie-lstar\nPB626_EPD_GAMMA=1.2"}
        desktop-display {set ::lastSave [lrange $args 2 end-1]; return ""}
        default {error "unexpected privileged operation: $args"}
    }
}
proc bgerror {msg} {puts stderr $msg; exit 1}
if {[catch {source display/pb626-display-settings; update} msg]} {
    puts stderr $::errorInfo
    exit 1
}
if {[llength [.tabs tabs]] != 1 || $::gray ne "photo" || $::gamma ne "1.2"} {error "Renderer settings state mismatch"}
if {[winfo exists .tabs.display.canvas.body.brightness] || [winfo exists .tabs.display.canvas.body.panels]} {error "Non-renderer controls leaked into app"}
set ::gamma 1.4
desktopApply display
if {$::lastSave ne {desktop-display photo 16 du cie-lstar 1.4 0 0}} {error "Renderer setting not saved"}
destroy .
puts "Independent renderer settings: OK"
exit 0
