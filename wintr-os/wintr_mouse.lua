-- Wintr Mouse. The installer prepends local smooth, back, forward and bolt settings.
libinput:register({1})

local E = evdev
local wheel, hires = E.REL_WHEEL, E.REL_WHEEL_HI_RES
local tick = 8000 -- microseconds
local pending = {} -- one plugin timer shared by all matching mice

local function matches(device, caps)
    local info = device:info()
    if info.vid ~= 0x046d then return false end
    if info.bustype ~= E.BUS_USB and info.bustype ~= E.BUS_BLUETOOTH then return false end
    -- This receiver exposes one generic mouse interface. Only opt in explicitly.
    if info.pid == 0xc548 then
        if bolt ~= true or info.bustype ~= E.BUS_USB
           or device:name() ~= "Logitech USB Receiver Mouse" then return false end
    elseif info.pid ~= 0xb02c and not device:name():lower():match("%f[%w]m%s?750l?%f[%W]") then
        return false
    end
    local props = device:udev_properties()
    return props.ID_INPUT_MOUSE and not props.ID_INPUT_KEYBOARD and not caps[E.KEY_A]
        and not props.ID_INPUT_TOUCHPAD and not props.ID_INPUT_TOUCHSCREEN
        and not props.ID_INPUT_TABLET and not props.ID_INPUT_JOYSTICK
        and caps[E.REL_X] and caps[E.REL_Y] and caps[E.BTN_LEFT] and caps[E.BTN_RIGHT]
        and (caps[wheel] or caps[hires])
end

local function emit(frame, usage, value)
    frame[#frame + 1] = {usage = usage, value = value}
end

local function scroll(state, frame, delta)
    if delta == 0 then return end
    emit(frame, hires, delta)
    state.remainder = state.remainder + delta
    -- Integer division rounds negative numbers down. Count only complete detents.
    local clicks = math.abs(state.remainder) // 120
    if clicks > 0 then
        if state.remainder < 0 then clicks = -clicks end
        state.remainder = state.remainder - clicks * 120
        emit(frame, wheel, clicks)
    end
end

local function schedule(state, device, frame, delta)
    if delta == 0 then return end
    -- Emit the first step immediately. Overlapping turns share seven bounded
    -- slots so even a fast spin cannot build up an ever-growing scroll tail.
    local amount = math.abs(delta)
    local sign = delta < 0 and -1 or 1
    local n = math.min(amount, 8)
    local step = amount // n
    local extra = amount % n
    scroll(state, frame, sign * (step + (extra > 0 and 1 or 0)))
    if n == 1 then return end
    for i = 1, n - 1 do
        local part = sign * (step + (i < extra and 1 or 0))
        state.tail[i] = (state.tail[i] or 0) + part
    end
    if not next(pending) then libinput:timer_set_relative(tick) end
    pending[state] = device
end

if smooth == true then
    libinput:connect("timer-expired", function()
        for state, device in pairs(pending) do
            local delta = table.remove(state.tail, 1)
            if delta ~= 0 then
                local frame = {}
                scroll(state, frame, delta)
                device:append_frame(frame)
            end
            if #state.tail == 0 then pending[state] = nil end
        end
        if next(pending) then libinput:timer_set_relative(tick) end
    end)
end

local function button_map(device, caps)
    local target = {
        back = caps[E.BTN_SIDE] and E.BTN_SIDE or (caps[E.BTN_BACK] and E.BTN_BACK or E.BTN_SIDE),
        forward = caps[E.BTN_EXTRA] and E.BTN_EXTRA or (caps[E.BTN_FORWARD] and E.BTN_FORWARD or E.BTN_EXTRA),
        middle = E.BTN_MIDDLE,
    }
    local map = {}
    local function assign(action, original, first, second)
        local dst = target[action]
        if not dst or action == original or not (caps[first] or caps[second]) then return end
        if not caps[dst] then device:enable_evdev_usage(dst) end
        if caps[first] then map[first] = dst end
        if caps[second] then map[second] = dst end
        -- A physical button sharing the destination also needs reference counting.
        map[dst] = map[dst] or dst
    end
    assign(back, "back", E.BTN_SIDE, E.BTN_BACK)
    assign(forward, "forward", E.BTN_EXTRA, E.BTN_FORWARD)
    return map
end

libinput:connect("new-evdev-device", function(device)
    local caps = device:usages()
    if not matches(device, caps) then return end
    local map = button_map(device, caps)
    if smooth ~= true and not next(map) then return end
    if smooth == true then
        if not caps[hires] then device:enable_evdev_usage(hires) end
        if not caps[wheel] then device:enable_evdev_usage(wheel) end
        device:disable_feature("wheel-debouncing")
    end

    local state = {tail = {}, remainder = 0}
    local held, count = {}, {}
    local function button(frame, src, dst, value)
        if value == 1 and not held[src] then
            held[src] = true
            count[dst] = (count[dst] or 0) + 1
            if count[dst] == 1 then emit(frame, dst, 1) end
        elseif value == 0 and held[src] then
            held[src] = nil
            count[dst] = count[dst] - 1
            if count[dst] == 0 then emit(frame, dst, 0) end
        end
    end

    device:connect("device-removed", function()
        if pending[state] then
            pending[state] = nil
            if not next(pending) then libinput:timer_cancel() end
        end
    end)

    device:connect("evdev-frame", function(dev, frame)
        local out, high, low = nil, nil, 0
        for i, event in ipairs(frame) do
            local code, value = event.usage, event.value
            local dst = map[code]
            if dst or (smooth == true and (code == hires or code == wheel)) then
                if not out then
                    out = {}
                    for j = 1, i - 1 do out[j] = frame[j] end
                end
                if dst then
                    button(out, code, dst, value)
                elseif code == hires then
                    high = (high or 0) + value
                else
                    low = low + value
                end
            elseif out then
                out[#out + 1] = event
            end
        end
        -- Both wheel codes in one frame describe the same motion.
        if high or low ~= 0 then schedule(state, dev, out, high or low * 120) end
        return out -- nil leaves unrelated frames untouched
    end)
end)
