-- shot.lua: screenshot pass over the DEMO=1 build (no FujiNet needed).
--
-- Keypad 1 launches the cart from the OS menu; the canned fix, trail and
-- track draw. Snapshots: 0000 the map, 0001 the crew screen (keypad 1),
-- 0002 the map again after a key returns from it. MAME adds one more at
-- exit.
--
-- Scheduled in FRAMES (manager.machine.time.seconds is an integer field: a
-- fractional threshold against it turns a tap into a one-second hold), and
-- the frame notifier is kept in a global: this MAME has no
-- emu.register_frame, and an unreferenced subscription is collected.
--
--   mame astrocde ... -autoboot_script emu/shot.lua -video none \
--        -sound none -seconds_to_run 20 -snapshot_directory build/shot
local FPS = 60

local function port_by_suffix(suffix)
    for tag, port in pairs(manager.machine.ioport.ports) do
        if tag:sub(-#suffix) == suffix then return port end
    end
    return nil
end

local function tap(name, field)
    local p = port_by_suffix(name)
    if p then p:field(field):set_value(1) end
end
local function untap(name, field)
    local p = port_by_suffix(name)
    if p then p:field(field):clear_value() end
end

local acts = {}
local function at(sec, fn) acts[#acts + 1] = {math.floor(sec * FPS), fn} end
local function press(sec, name, field)         -- ~8 frames: a single tap
    at(sec, function() tap(name, field) end)
    at(sec + 0.13, function() untap(name, field) end)
end
local function shot(sec, label)
    at(sec, function()
        emu.print_info("shot.lua: snapshot (" .. label .. ")")
        manager.machine.video:snapshot()
    end)
end

press(3.0, "KEYPAD3", 0x10)                    -- keypad 1: launch from the menu
shot(8.0, "map")
press(9.0, "KEYPAD3", 0x10)                    -- keypad 1: the crew
shot(12.0, "crew")
press(13.0, "KEYPAD2", 0x20)                   -- keypad 0: back to the map
shot(16.0, "map again")

table.sort(acts, function(a, b) return a[1] < b[1] end)

local i, frame = 1, 0
_G.SUB = emu.add_machine_frame_notifier(function()
    frame = frame + 1
    while i <= #acts and frame >= acts[i][1] do
        acts[i][2]()
        i = i + 1
    end
end)
