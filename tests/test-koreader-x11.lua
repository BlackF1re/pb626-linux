-- Exercise the shipped LuaJIT + SDL3 input bridge with real X11 pointer events.
-- Xvfb/XTest has no physical ELAN contacts: this is not a hardware touch test.
require("setupkoenv")
local ffi = require("ffi")
local time = require("ui/time")
local bridge = require("ffi/SDL3")
local C = ffi.C
ffi.cdef[[const char *SDL_GetHint(const char *name);]]

bridge.open(320, 480, 0, 0)
assert(ffi.string(bridge.SDL.SDL_GetCurrentVideoDriver()) == "x11")
local hint = bridge.SDL.SDL_GetHint("SDL_VIDEO_X11_XINPUT2")
assert(hint ~= nil and ffi.string(hint) == arg[1], "unexpected XI2 mode")
-- Drain startup events. The test is bounded even if SDL repeatedly interrupts.
local deadline = time.now() + time.s(2)
while time.now() < deadline do
    local ok, ev = bridge.waitForEvent(0, 0)
    if not ok and ev == C.ETIME then break end
end
local command = [[
    win=$(xdotool search --sync --onlyvisible --name '^KOReader$' | head -n 1) &&
    xprop -id "$win" WM_CLASS | grep -E '^WM_CLASS\(STRING\) = "[^"]*", "KOReader"
    xdotool mousemove --window "$win" 40 60 click 1 &&
    xdotool mousemove --window "$win" 80 100 click 1 &&
    xdotool mousemove --window "$win" 120 140 mousedown 1 sleep 0.05 mousemove --window "$win" 160 180 mouseup 1
]]
assert(os.execute(command) == 0, "XTest pointer injection failed")
local tracking = {}
deadline = time.now() + time.s(5)
while time.now() < deadline and #tracking < 6 do
    local ok, events = bridge.waitForEvent(0, 20000)
    if ok then
        for _, ev in ipairs(events) do
            if ev.type == C.EV_ABS and ev.code == C.ABS_MT_TRACKING_ID then
                tracking[#tracking + 1] = ev.value
            end
        end
    else
        assert(events == C.ETIME or events == C.EINTR or events == C.ENOSYS, "unexpected SDL wait result")
    end
end
assert(#tracking == 6, "missing pointer contact/release events: " .. table.concat(tracking, ","))
for i = 1, 6 do
    assert(tracking[i] == (i % 2 == 1 and 0 or -1), "unexpected contact sequence")
end
bridge.SDL.SDL_Quit()
print("KOReader SDL3 X11 pointer contact/release sequence OK (XI2 hint " .. arg[1] .. ")")
 &&
    xdotool windowfocus --sync "$win" &&
    xdotool mousemove --window "$win" 40 60 click 1 &&
    xdotool mousemove --window "$win" 80 100 click 1 &&
    xdotool mousemove --window "$win" 120 140 mousedown 1 sleep 0.05 mousemove --window "$win" 160 180 mouseup 1
]]
assert(os.execute(command) == 0, "XTest pointer injection failed")
local tracking = {}
deadline = time.now() + time.s(5)
while time.now() < deadline and #tracking < 6 do
    local ok, events = bridge.waitForEvent(0, 20000)
    if ok then
        for _, ev in ipairs(events) do
            if ev.type == C.EV_ABS and ev.code == C.ABS_MT_TRACKING_ID then
                tracking[#tracking + 1] = ev.value
            end
        end
    else
        assert(events == C.ETIME or events == C.EINTR or events == C.ENOSYS, "unexpected SDL wait result")
    end
end
assert(#tracking == 6, "missing pointer contact/release events: " .. table.concat(tracking, ","))
for i = 1, 6 do
    assert(tracking[i] == (i % 2 == 1 and 0 or -1), "unexpected contact sequence")
end
bridge.SDL.SDL_Quit()
print("KOReader SDL3 X11 pointer contact/release sequence OK (XI2 hint " .. arg[1] .. ")")
