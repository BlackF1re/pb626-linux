#!/usr/bin/wish
# On-demand, touch-oriented control centre. No resident settings daemon.
# Keep the recovery path for display preferences usable even at high Xorg DPI.
# Other clients retain their configured DPI; only this compact settings UI caps
# point scaling when the screen is too small for its navigation and dialogs.
if {[winfo screenwidth .] <= 1024 && [tk scaling] > 1.65} {tk scaling 1.65}
tk_setPalette background white foreground black activeBackground #cccccc \
    activeForeground black selectBackground black selectForeground white
option add *Font {{Liberation Sans} 15}
option add *Button.padY 10
option add *Button.padX 14
option add *Button.anchor w
option add *Button.relief flat
option add *Button.background #eeeeee
option add *Button.borderWidth 0
option add *Button.activeBackground black
option add *Button.activeForeground white
option add *Scale.sliderLength 40
option add *highlightColor black
ttk::style theme use clam
ttk::style configure TNotebook -background white -borderwidth 0
ttk::style configure TNotebook.Tab -padding {12 14} -font {{Liberation Sans} 14 bold} -foreground black -background #eeeeee -borderwidth 0
ttk::style map TNotebook.Tab -background {selected black active #eeeeee} -foreground {selected white}
wm geometry . [expr {min(720, [winfo screenwidth .])}]x[expr {min(900, [winfo screenheight .]-60)}]

proc section {parent name title {description ""}} {
    frame $parent.$name -background white
    frame $parent.$name.line -height 1 -background black
    label $parent.$name.title -text $title -anchor w -font {{Liberation Sans} 19 bold}
    pack $parent.$name.line -fill x -pady {12 7}
    pack $parent.$name.title -fill x
    if {$description ne ""} {
        label $parent.$name.description -text $description -anchor w -justify left -wraplength 540 -font {{Liberation Sans} 12}
        pack $parent.$name.description -fill x -pady {2 4}
    }
    pack $parent.$name -fill x -padx 16 -pady {3 6}
}
proc gear {canvas} {
    set points {}
    for {set i 0} {$i < 32} {incr i} {
        set radius [expr {$i % 4 in {1 2} ? 19.0 : 15.0}]
        set angle [expr {$i * 2.0 * acos(-1) / 32}]
        lappend points [expr {22 + $radius*cos($angle)}] [expr {22 + $radius*sin($angle)}]
    }
    $canvas create polygon $points -fill black -outline black
    $canvas create oval 13 13 31 31 -fill white -outline white
}
proc readfile {path} {
    if {[catch {set fd [open $path r]}]} {return ""}
    set failed [catch {set value [string trim [read $fd]]}]
    catch {close $fd}
    if {$failed} {return ""}
    return $value
}
proc query {args} {
    if {[catch {exec /usr/bin/timeout -k 2s 15s /usr/bin/doas /usr/sbin/pb626-admin {*}$args 2>@1} result]} {
        tk_messageBox -icon error -title "Operation failed" -message $result
        return -code error $result
    }
    return $result
}
proc act {args} {
    return [expr {![catch {query {*}$args}]}]
}
proc term {title args} {
    if {[catch {exec xterm -T $title -e {*}$args &} err]} {
        tk_messageBox -icon error -message $err
    }
}
proc choiceAccept {dialog variable value command} {
    destroy $dialog
    set old [set $variable]
    set $variable $value
    if {$command ne "" && [{*}$command] eq "0"} {set $variable $old}
}
proc choiceRelease {dialog list variable choices command y rootY} {
    if {abs($rootY - $::choiceStartY) > 12} {return}
    set row [$list nearest $y]
    lassign [$list bbox $row] x top width height
    if {$height eq "" || $y < $top || $y >= $top + $height} {return}
    choiceAccept $dialog $variable [lindex $choices $row] $command
}
proc choiceDialog {owner caption variable choices command} {
    set parent [winfo toplevel $owner]
    set d $parent.picker
    if {$parent eq "."} {set d .picker}
    if {[winfo exists $d]} {raise $d; return}
    toplevel $d
    wm withdraw $d
    wm title $d $caption
    wm transient $d $parent
    label $d.title -text $caption -font {{Liberation Sans} 19 bold} -anchor w
    pack $d.title -fill x -padx 18 -pady 14
    frame $d.body
    listbox $d.body.list -font {{Liberation Sans} 20} -height 1 \
        -width 19 -exportselection 0 -relief flat -borderwidth 0
    set list $d.body.list
    $list insert end {*}$choices
    pack $list -side left -fill both -expand 1
    pack $d.body -fill both -expand 1 -padx 18
    button $d.cancel -text "Cancel" -command [list destroy $d]
    pack $d.cancel -fill x -padx 18 -pady 14
    update idletasks
    set oneRow [winfo reqheight $list]
    set heightBudget [expr {[winfo vrootheight $parent] - 64 - [winfo reqheight $d]}]
    $list configure -height 2
    update idletasks
    set rowHeight [expr {max(1, [winfo reqheight $list] - $oneRow)}]
    set visibleRows [expr {min([llength $choices], 1 + max(0, $heightBudget) / $rowHeight)}]
    $list configure -height $visibleRows
    if {$visibleRows < [llength $choices]} {
        scrollbar $d.body.scroll -width 28 -command [list $list yview]
        $list configure -yscrollcommand [list $d.body.scroll set]
        pack $d.body.scroll -side right -fill y -before $list
        bind $list <B1-Motion> "[list choiceDrag $list %Y $rowHeight]; break"
    }
    set row [lsearch -exact $choices [set $variable]]
    if {$row >= 0} {$list selection set $row; $list see $row}
    bind $list <ButtonPress-1> {set ::choiceStartY %Y; set ::choiceScrollY %Y}
    bind $list <ButtonRelease-1> "[list choiceRelease $d $list $variable $choices $command %y %Y]; break"
    bind $list <Return> "[list choiceKeyboard $d $list $variable $choices $command]; break"
    bind $d <Escape> [list destroy $d]
    wm deiconify $d
    grab $d
    focus $list
}
proc choiceDrag {list rootY rowHeight} {
    set rows [expr {int(($::choiceScrollY - $rootY) / double($rowHeight))}]
    if {$rows} {
        $list yview scroll $rows units
        incr ::choiceScrollY [expr {-$rowHeight*$rows}]
    }
}
proc choiceKeyboard {dialog list variable choices command} {
    set row [lindex [$list curselection] 0]
    if {$row ne ""} {choiceAccept $dialog $variable [lindex $choices $row] $command}
}
proc choose {parent name caption variable choices {command ""}} {
    frame $parent.$name
    label $parent.$name.label -text $caption -anchor w -justify left -wraplength 540
    set select $parent.$name.select
    if {![string match ::* $variable]} {set variable ::$variable}
    button $select -textvariable $variable -width 14 -anchor e \
        -command [list choiceDialog $select $caption $variable $choices $command]
    pack $select -side right
    pack $parent.$name.label -side left -fill x -expand 1 -padx {0 12}
    pack $parent.$name -fill x -padx 16 -pady 4
}
proc makeSwitch {name on} {
    image create photo $name -width 49 -height 28
    for {set y 0} {$y < 28} {incr y} {
        set dy [expr {$y-13.5}]
        for {set x 0} {$x < 49} {incr x} {
            set dx [expr {max(13-$x, $x-35, 0)}]
            set r [expr {$dx*$dx+$dy*$dy}]
            if {$r > 196} {continue}
            set knob [expr {($x-($on ? 35 : 13))**2+$dy*$dy <= 81}]
            $name put [expr {($on && !$knob) || (!$on && ($knob || $r >= 144)) ? "#000000" : "#ffffff"}] -to $x $y
        }
    }
}
makeSwitch switchOff 0
makeSwitch switchOn 1
proc toggle {widget caption variable command} {
    frame $widget
    label $widget.label -text $caption -anchor w -justify left -wraplength 420
    checkbutton $widget.control -variable $variable -indicatoron 0 -image switchOff -selectimage switchOn \
        -borderwidth 0 -relief flat -offrelief flat -overrelief flat -width 64 -height 44 \
        -background white -activebackground #eeeeee -selectcolor white -command $command
    bind $widget.label <ButtonRelease-1> [list toggleLabel $widget.control %Y]
    pack $widget.control -side right
    pack $widget.label -side left -fill x -expand 1
    pack $widget -fill x -padx 16 -pady 3
}
proc toggleLabel {widget y} {
    if {[info exists ::swipeStartY] && abs($y - $::swipeStartY) < 12} {$widget invoke}
    swipeEnd
}
proc saveToggle {variable command} {
    upvar #0 $variable value
    if {![{*}$command]} {set value [expr {!$value}]}
}
proc renderToggle {variable other} {
    upvar #0 $variable value $other alternative
    set old $alternative
    if {$value} {set alternative 0}
    if {![desktopApply display]} {
        set value [expr {!$value}]
        set alternative $old
    }
}
