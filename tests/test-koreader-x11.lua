-- Check the window identity and the pointer bridge in the shipped ARM package.
require("setupkoenv")
local ffi = require("ffi")
local time = require("ui/time")
local bridge = require("ffi/SDL3")
local C = ffi.C

bridge.open(320, 480, 0, 0)
assert(ffi.string(bridge.SDL.SDL_GetCurrentVideoDriver()) == "x11")

local deadline = time.now() + time.s(2)
while time.now() < deadline do
    local ok, ev = bridge.waitForEvent(0, 0)
    if not ok and ev == C.ETIME then break end
end

local command = [[
    win=$(xdotool search --sync --onlyvisible --name '^KOReader$' | head -n 1) &&
    xprop -id "$win" WM_CLASS | grep -E '^WM_CLASS\(STRING\) = "[^"]*", "KOReader"$' &&
    xdotool windowfocus --sync "$win" &&
    xdotool mousemove --window "$win" 40 60 click 1 &&
    xdotool mousemove --window "$win" 80 100 click 1 &&
    xdotool mousemove --window "$win" 120 140 mousedown 1 sleep 0.05 mousemove --window "$win" 160 180 mouseup 1
]]
assert(os.execute(command) == 0, "KOReader window identity or pointer injection failed")

local contacts = 0
deadline = time.now() + time.s(5)
while time.now() < deadline and contacts < 6 do
    local ok, events = bridge.waitForEvent(0, 20000)
    if ok then
        for _, ev in ipairs(events) do
            if ev.type == C.EV_ABS and ev.code == C.ABS_MT_TRACKING_ID then
                assert(ev.value == (contacts % 2 == 0 and 0 or -1), "unexpected contact sequence")
                contacts = contacts + 1
            end
        end
    else
        assert(events == C.ETIME or events == C.EINTR or events == C.ENOSYS, "unexpected SDL wait result")
    end
end
assert(contacts == 6, "missing pointer contact/release events")
bridge.SDL.SDL_Quit()
print("KOReader X11 window identity and pointer contact sequence: OK")
