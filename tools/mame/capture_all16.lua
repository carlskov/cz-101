-- Capture all 16 factory presets in MAME 0.285, each with C4 held 1.5s.
-- See tools/mame/README.md for the complete command. Capture 55 seconds at
-- 40 kHz. This script depends on the MAME 0.285 CZ-101 input field names,
-- firmware bank address 0x8026, and 50 Hz frame callback.
--
-- Panel has only Tone 1-8; bit 3 of patch_index (0x8026) selects the upper
-- bank (presets 9-16) and the Select button (kc10) toggles it.
-- Note-on for preset i at t = 2.6 + 3.2*i seconds.
local m = manager.machine

local pb = m.ioport.ports[":PB"]
local power = pb.fields["Power"]

local cpu = nil
for tag, dev in pairs(m.devices) do
    if tag == ":maincpu" then cpu = dev end
end
local sp = cpu.spaces["program"]

local function find_field(name)
    for tag, port in pairs(m.ioport.ports) do
        local f = port.fields[name]
        if f then return f end
    end
    return nil
end

local preset_btn = find_field("Preset")
local select_btn = find_field("Select")
local c4 = find_field("C4")

local function press(f) f:set_value(1) end
local function release(f) f:set_value(0) end

local function upper_bank()
    return (sp:read_u8(0x8026) & 0x08) ~= 0
end

local events = {}
local function at(f, fn) events[f] = fn end

local BASE = 80      -- 1.6s: boot margin
local BLOCK = 160    -- 3.2s per preset

for i = 0, 15 do
    local base = BASE + i * BLOCK
    local want_upper = i >= 8
    local tone = find_field("Tone " .. (i % 8 + 1))

    -- Ensure the correct bank via the Select toggle (reads patch_index).
    at(base, function()
        if upper_bank() ~= want_upper then
            press(select_btn)
            print(string.format("preset %d: toggling Select (bank -> %s)", i, want_upper and "upper" or "lower"))
        end
    end)
    at(base + 12, function() release(select_btn) end)
    at(base + 15, function() press(preset_btn) end)
    at(base + 27, function() release(preset_btn) end)
    at(base + 30, function() if tone then press(tone) end end)
    at(base + 42, function() if tone then release(tone) end end)
    at(base + 50, function()
        press(c4)
        print(string.format("NOTE ON preset %d at frame %d (t=%.2fs) idx=0x%02x",
            i, base + 50, (base + 50) / 50, sp:read_u8(0x8026)))
    end)
    at(base + 125, function() release(c4) end)
end

local frame = 0
-- Intentionally preserved from the reference capture. MAME 0.285 marks this
-- deprecated but still invokes it every frame; the replacement notifier API
-- did not reproduce the complete 55-second capture reliably.
emu.register_frame(function()
    frame = frame + 1
    if frame == 10 then
        local v = pb:read()
        print(string.format("PB=0x%02x", v))
        if v ~= 0x90 then
            power:set_value(0x80)
            print("power flipped")
        end
    end
    local fn = events[frame]
    if fn then fn() end
end)

print("script armed: 16 presets, note-on t = 2.6 + 3.2*i")
