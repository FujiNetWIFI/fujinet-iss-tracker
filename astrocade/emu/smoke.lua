-- smoke.lua: headless live run against a fujinet-pc (FUJINET_TCP).
--
-- Launch with keypad 1, let the first position and the ground track land,
-- snapshot the map (0000); keypad 1 for the live crew list (0001); keypad
-- 0 back to the map (0002); keypad 2 refetches the track (0003). MAME adds
-- one more at exit. Run it at normal speed: the network is real time.
--
-- Scheduled in FRAMES, with the notifier kept in a global (see shot.lua).
--
--   FUJINET_TCP=127.0.0.1:9995 mame astrocde ... \
--        -autoboot_script emu/smoke.lua -video none -sound none \
--        -seconds_to_run 90 -snapshot_directory build/smoke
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
        emu.print_info("smoke.lua: snapshot (" .. label .. ")")
        manager.machine.video:snapshot()
    end)
end

press(3.0, "KEYPAD3", 0x10)                    -- keypad 1: launch from the menu
shot(35.0, "map")
press(36.0, "KEYPAD3", 0x10)                   -- keypad 1: the crew
shot(55.0, "crew")
press(56.0, "KEYPAD2", 0x20)                   -- keypad 0: back to the map
shot(59.0, "map again")
press(60.0, "KEYPAD2", 0x10)                   -- keypad 2: refetch the track
shot(85.0, "track refetched")

table.sort(acts, function(a, b) return a[1] < b[1] end)

local i, frame = 1, 0
_G.SUB = emu.add_machine_frame_notifier(function()
    frame = frame + 1
    while i <= #acts and frame >= acts[i][1] do
        acts[i][2]()
        i = i + 1
    end
end)
