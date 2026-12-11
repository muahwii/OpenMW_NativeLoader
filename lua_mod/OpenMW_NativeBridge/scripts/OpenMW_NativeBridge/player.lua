print("[CSSE:Live] NativeBridge player.lua executing | _G.csse=" .. tostring(type(_G.csse)) .. " | getVersion=" .. tostring(type(_G.csse) == "table" and type(_G.csse.getVersion) or "nil"))
local vfs = require('openmw.vfs')
local function cmd(c) print("__OMWSE__:" .. c) end
local function st()
    if not vfs.fileExists("native_state.txt") then return { loaded = false } end
    local f = vfs.open("native_state.txt"); if not f then return { loaded = false } end
    local t = f:read("*a"); f:close()
    local res = {}
    for k, v in t:gmatch("([%w_]+)=([^\r\n]*)") do res[k] = v end
    res.loaded = (res.loaded == "1")
    res.apiVersion = tonumber(res.apiVersion) or 0
    res.reloadCount = tonumber(res.reloadCount) or 0
    return res
end
local KEY_MAP = {
    LMB=1, RMB=2, MMB=4, MOUSE4=8, MOUSE5=16, SHIFT=32, CTRL=64, ALT=128,
    SPACE=256, TAB=512, ESC=1024, ENTER=2048,
    F1=4096, F2=8192, F3=16384, F4=32768, F5=65536, F6=131072, F7=262144, F8=524288, F10=1048576, F12=2097152
}
local lastEvtSeq = 0
local listeners = {}
local function dispatchEvt(ch, pay)
    for _, key in ipairs({ ch, "*" }) do
        local list = listeners[key]
        if list then
            for i = 1, #list do
                pcall(list[i], pay, ch)
            end
        end
    end
end
local api
api = {
    onEvent = function(ch, fn)
        if type(ch) == "string" and ch ~= "" and type(fn) == "function" then
            listeners[ch] = listeners[ch] or {}
            listeners[ch][#listeners[ch] + 1] = fn
        end
    end,
    offEvent = function(ch, fn)
        local list = listeners[ch]
        if not list then return end
        for i = #list, 1, -1 do
            if fn == nil or list[i] == fn then table.remove(list, i) end
        end
    end,
    version = 16,
    callNative = function(fnName, arg)
        local nm = tostring(fnName or ""):gsub("[^%w_.-]", "")
        if nm == "" then return "" end
        api.sendPluginCommand("CALL_NATIVE", nm .. "|" .. tostring(arg or ""):gsub("[\r\n]", " "))
        return st()["ncall_" .. nm] or ""
    end,
    bindNative = function(fnList)
        local proxy = {}
        for _, fnName in ipairs(fnList or {}) do
            local nm = tostring(fnName)
            proxy[nm] = function(arg) return api.callNative(nm, arg) end
        end
        return proxy
    end,
    scanPattern = function(symbolName, idaPattern)
        local nm = tostring(symbolName or ""):gsub("[^%w_.-]", "")
        if nm == "" then return "0x0" end
        local pat = tostring(idaPattern or ""):gsub("[^0-9A-Fa-f? ]", "")
        api.sendPluginCommand("SCAN_PATTERN", nm .. "|" .. pat)
        return st()["addr_" .. nm] or "0x0"
    end,
    invokeRva = function(rvaHex, sig, ...)
        local r = tostring(rvaHex or ""):gsub("^0[xX]", ""):gsub("[^0-9A-Fa-f]", "")
        local sg = tostring(sig or "")
        local validSigs = {
            v=true, vi=true, vs=true, vii=true, vis=true, vsi=true, vss=true,
            viii=true, viis=true, visi=true, viiii=true, vif=true, viff=true, vf=true,
            i=true, ii=true, is=true, iii=true, iis=true, isi=true, iiii=true, ['if']=true, iff=true,
            f=true, ff=true, fi=true, fif=true
        }
        if r == "" or not validSigs[sg] then return "ERR: unsupported signature" end
        local argc = #sg - 1
        local nvar = select("#", ...)
        if nvar > argc then return "ERR: too many arguments" end
        local parts = { r, sg }
        for idx = 1, argc do
            local ptype = sg:sub(idx + 1, idx + 1)
            local val = (idx <= nvar) and select(idx, ...) or nil
            if val == nil then
                parts[#parts + 1] = (ptype == "s") and "" or "0"
            else
                parts[#parts + 1] = tostring(val):gsub("[\r\n|]", " ")
            end
        end
        api.sendPluginCommand("INVOKE_RVA", table.concat(parts, "|"))
        return st().lastRvaInvoke or ""
    end,
    submitAsyncTask = function(taskId, fnName, arg)
        local tid = tostring(taskId or ""):gsub("[^%w_.-]", "")
        local nm = tostring(fnName or ""):gsub("[^%w_.-]", "")
        if tid == "" or nm == "" then return "" end
        api.sendPluginCommand("SUBMIT_ASYNC", tid .. "|" .. nm .. "|" .. tostring(arg or ""):gsub("[\r\n|]", " "))
        return st()["async_" .. tid] or ""
    end,
    peekMemoryRva = function(hexRva, len)
        local r = tostring(hexRva or "1000"):gsub("^0[xX]", ""):gsub("[^0-9A-Fa-f]", "")
        api.sendPluginCommand("MEM_PEEK", string.format("%s|%d", r ~= "" and r or "1000", math.max(1, math.min(64, math.floor(tonumber(len) or 16)))))
    end,
    getPeInfo = function()
        local x = st()
        return { entryRva = x.peEntryRva or "", codeBytes = tonumber(x.peCodeBytes) or 0, sections = x.peSections or "", probeHex = x.probeHex or "" }
    end,
    spawnPhysicsBody = function(id, x, y, z, vx, vy, vz, grav, groundZ)
        local tag = tostring(id or "proj"):gsub("[^%w_-]", "")
        api.sendPluginCommand("PHYS_SPAWN", string.format("%s|%.1f|%.1f|%.1f|%.1f|%.1f|%.1f|%.1f|%.1f",
            tag, tonumber(x) or 0, tonumber(y) or 0, tonumber(z) or 120,
            tonumber(vx) or 0, tonumber(vy) or 450, tonumber(vz) or 220,
            tonumber(grav) or -680, tonumber(groundZ) or 0))
    end,
    applyPhysicsImpulse = function(id, ix, iy, iz)
        local tag = tostring(id or "proj"):gsub("[^%w_-]", "")
        api.sendPluginCommand("PHYS_IMPULSE", string.format("%s|%.1f|%.1f|%.1f", tag, tonumber(ix) or 0, tonumber(iy) or 0, tonumber(iz) or 0))
    end,
    getPhysicsSnapshot = function()
        local x = st()
        return {
            active = (x.physEngineActive == "1"),
            hz = tonumber(x.physEngineHz) or 0,
            bodies = tonumber(x.physBodies) or 0,
            stepUs = tonumber(x.physStepUs) or 0,
            radar = tostring(x.physRadar or "")
        }
    end,
    execLua = function(code)
        local src = tostring(code or "")
        if src == "" then return "ERR: empty code" end
        local loader = loadstring or load
        if not loader then return "ERR: dynamic load unavailable" end
        local okI, ifaces = pcall(require, 'openmw.interfaces')
        local env = {
            I = okI and ifaces or {}, api = api, math = math, string = string, table = table,
            tostring = tostring, tonumber = tonumber, pairs = pairs, ipairs = ipairs, type = type, pcall = pcall
        }
        local okU, uim = pcall(require, 'openmw.ui'); if okU then env.ui = uim end
        local okS, slf = pcall(require, 'openmw.self'); if okS then env.self = slf end
        local okT, typ = pcall(require, 'openmw.types'); if okT then env.types = typ end
        local fn, err = loader(src, "=LiveREPL", "t", env)
        if not fn then
            local msg = "ERR: " .. tostring(err):gsub("[\r\n]+", " ")
            cmd("EVAL_RES|" .. msg); return msg
        end
        if setfenv then pcall(setfenv, fn, env) end
        local ok, r1, r2 = pcall(fn)
        local out = ok and ("OK: " .. tostring(r1 ~= nil and r1 or "nil") .. (r2 ~= nil and (", " .. tostring(r2)) or "")) or ("ERR: " .. tostring(r1):gsub("[\r\n]+", " "))
        cmd("EVAL_RES|" .. out:sub(1, 300))
        return out
    end,
    beginProfile = function(tag)
        local k = tostring(tag or "default")
        api._profStart = api._profStart or {}
        api._profStart[k] = api.getQpcMicros()
    end,
    endProfile = function(tag)
        local k = tostring(tag or "default")
        local t0 = api._profStart and api._profStart[k]
        if not t0 then return 0 end
        local dt = math.max(0, api.getQpcMicros() - t0)
        api._profStats = api._profStats or {}
        local rec = api._profStats[k] or { lastUs = 0, peakUs = 0, calls = 0 }
        rec.lastUs = dt; rec.calls = rec.calls + 1
        local isPeak = dt > rec.peakUs
        if isPeak then rec.peakUs = dt end
        api._profStats[k] = rec
        if isPeak or dt >= 500 then
            cmd("PROF|" .. k:gsub("[\r\n|]", "") .. "|" .. tostring(math.floor(dt)))
        end
        return dt
    end,
    getHotspots = function()
        return api._profStats or {}
    end,
    getLoadedPlugins = function()
        local out = {}
        for item in tostring(st().loadedPlugins or ""):gmatch("([^,]+)") do
            if item ~= "" then out[#out + 1] = item end
        end
        return out
    end,
    getCareerStats = function()
        local x = st()
        return {
            sessions = tonumber(x.customPluginSessions) or 0,
            pings = tonumber(x.customPluginPings) or 0,
            cells = tonumber(x.customPluginCells) or 0,
            hits = tonumber(x.customPluginHits) or 0,
            kills = tonumber(x.customPluginKills) or 0,
            bestHit = tonumber(x.customPluginBestHit) or 0,
            handshakes = api.getPluginConfigInt("OpenMW_NativeBridge", "linkedHandshakes", 0)
        }
    end,
    triggerHapticPulse = function(intensity, ms)
        local v = math.max(0.0, math.min(1.0, tonumber(intensity) or 0.5))
        local d = math.max(20, math.floor(tonumber(ms) or 90))
        api.rumble(v, v, d)
        if v >= 0.6 then api.beep(150, math.min(60, d)) end
    end,
    getPluginConfigInt = function(plg, key, defInt)
        return math.floor(tonumber(api.getPluginConfig(plg, key, tostring(math.floor(tonumber(defInt) or 0)))) or math.floor(tonumber(defInt) or 0))
    end,
    setPluginConfigInt = function(plg, key, intVal)
        api.setPluginConfig(plg, key, tostring(math.floor(tonumber(intVal) or 0)))
    end,
    incrementPluginConfigInt = function(plg, key, delta, defInt)
        local nxt = api.getPluginConfigInt(plg, key, defInt) + math.floor(tonumber(delta) or 1)
        api.setPluginConfigInt(plg, key, nxt)
        return nxt
    end,
    startTelemetryRecording = function() cmd("TEL_START") end,
    stopTelemetryRecording = function() cmd("TEL_STOP") end,
    clearTelemetryLog = function() cmd("TEL_CLEAR") end,
    bindKeyCommand = function(hexVk, ch, pay) if type(ch)=="string" and ch~="" then cmd("OV_BIND|" .. tostring(hexVk or "0x0"):gsub("[^0-9A-Fa-fxX]","") .. "|" .. ch:gsub("[\r\n|]","") .. "|" .. tostring(pay or ""):gsub("[\r\n]"," ")) end end,
    getPluginConfig = function(plg, key, defVal)
        local p = tostring(plg or ""):gsub("[^%w_-]", "")
        local k = tostring(key or ""):gsub("[^%w_.-]", "")
        if p == "" or k == "" then return tostring(defVal or "") end
        local cur = st()["cfg_" .. p .. "_" .. k]
        if cur ~= nil then return tostring(cur) end
        cmd("PLGCFG_GET|" .. p .. "|" .. k .. "|" .. tostring(defVal or ""):gsub("[\r\n]", " "))
        return tostring(defVal or "")
    end,
    setPluginConfig = function(plg, key, val)
        local p = tostring(plg or ""):gsub("[^%w_-]", "")
        local k = tostring(key or ""):gsub("[^%w_.-]", "")
        if p ~= "" and k ~= "" then cmd("PLGCFG_SET|" .. p .. "|" .. k .. "|" .. tostring(val or ""):gsub("[\r\n]", " ")) end
    end,
    pollPluginEvents = function()
        local raw = st().pluginEvents or ""
        local out = {}
        for item in raw:gmatch("([^;]+)") do
            local seqS, ch, pay = item:match("^(%d+)|([^|]+)|(.*)$")
            local seq = tonumber(seqS)
            if seq and seq > lastEvtSeq then
                lastEvtSeq = seq
                out[#out + 1] = { seq = seq, channel = ch, payload = pay }
            end
        end
        return out
    end,
    sendPluginCommand = function(ch, pay) if type(ch)=="string" and ch~="" then cmd("PLGCMD|" .. ch:gsub("[\r\n|]","") .. "|" .. tostring(pay or ""):gsub("[\r\n]"," ")) end end,
    getPluginValue = function(k) return tostring(st()[tostring(k or "")] or "") end,
    isLoaded = function() return st().loaded == true end,
    getState = st,
    getClipboard = function() return st().clipboard or "" end,
    getExeBase = function() return st().exeBase or "0x0" end,
    getQpcMicros = function() return tonumber(st().qpcUs) or 0 end,
    getMouseVelocity = function() local x=st(); return { dx=tonumber(x.mouseDx) or 0, dy=tonumber(x.mouseDy) or 0, peakSpeed=tonumber(x.mousePeakSpd) or 0 } end,
    getWindowMetrics = function() local x=st(); return { width=tonumber(x.winW) or 0, height=tonumber(x.winH) or 0, focused=(x.focused == "1") } end,
    getSystemStats = function() local x=st(); return { ramMB=tonumber(x.ramMB) or 0, reloadCount=x.reloadCount or 0 } end,
    getRenderMetrics = function() local x=st(); return { fps=tonumber(x.realFps) or 0, frameMs=tonumber(x.frameMs) or 0, frames=tonumber(x.frames) or 0, targetFps=tonumber(x.targetFps) or 0 } end,
    setTargetFps = function(fps) cmd(string.format("FPS_CAP|%d", math.floor(tonumber(fps) or 0))) end,
    setClipboard = function(t) if type(t) == "string" then cmd("CLIP|" .. t:gsub("[\r\n]", " ")) end end,
    beep = function(f, ms) cmd(string.format("BEEP|%d|%d", f or 650, ms or 60)) end,
    flashWindow = function() cmd("FLASH") end,
    rumble = function(l, r, ms) cmd(string.format("RUMBLE|%.2f|%.2f|%d", l or 0.5, r or 0.5, ms or 100)) end,
    requestReadBytes = function(rva, len) cmd(string.format("READMEM|%s|%d", tostring(rva), len or 4)) end,
    requestScan = function(pat) cmd("SCAN|" .. tostring(pat)) end,
    reloadBridge = function() cmd("RELOAD") end,
    reloadPlugins = function() cmd("RELOAD_DLLS") end,
    getExternalCommand = function() local x=st(); return tonumber(x.extCmdSeq) or 0, x.extCmd or "" end,
    toggleOverlay = function() cmd("OV_TOGGLE") end,
    setOverlayBanner = function(txt, ms) if type(txt)=="string" then cmd(string.format("OV_BANNER|%d|%s", tonumber(ms) or 1500, txt:gsub("[\r\n|]"," "))) end end,
    setOverlayConfig = function(x, y, hexRgb) cmd(string.format("OV_CFG|%d|%d|%s", math.floor(tonumber(x) or 18), math.floor(tonumber(y) or 18), tostring(hexRgb or "40B4FF"):gsub("[^0-9A-Fa-f]",""))) end,
    playSoundFile = function(path, vol) if type(path)=="string" then cmd(string.format("SND|%d|%s", math.floor((tonumber(vol) or 1.0)*1000), path:gsub("[\r\n|]",""))) end end,
    isKeyDown = function(name)
        local bit = KEY_MAP[string.upper(tostring(name or ""))]
        local mask = tonumber(st().keyMask) or 0
        if not bit or mask == 0 then return false end
        return (math.floor(mask / bit) % 2) == 1
    end,
    requestListFiles = function(subDir) cmd("LIST|" .. tostring(subDir or ""):gsub("[\r\n|]","")) end,
    requestReadFile = function(relPath) if type(relPath)=="string" then cmd("FREAD|" .. relPath:gsub("[\r\n|]","")) end end,
    writeTextFile = function(relPath, text) if type(relPath)=="string" then cmd("FWRITE|" .. relPath:gsub("[\r\n|]","") .. "|" .. tostring(text or ""):gsub("[\r\n]"," ")) end end,
    getIoResult = function() return st().ioResult or "" end,
    parsePresetText = function(raw)
        local t = {}
        for k, v in tostring(raw or ""):gmatch("([%w_.-]+)%s*=%s*([^\r\n]+)") do
            local vl = v:lower()
            if vl == "true" then t[k] = true elseif vl == "false" then t[k] = false elseif tonumber(v) then t[k] = tonumber(v) else t[k] = v end
        end
        return t
    end
}
local ui = require('openmw.ui')
local input = require('openmw.input')
local selfObj = require('openmw.self')
local okTypes, types = pcall(require, 'openmw.types'); if not okTypes then types = nil end
local lastCell = ""
local hitstopTimer = 0
local savedFpsCap = 0
local altTabSavedFps = nil
local hbTimer = 0
local saveTimer = 0
return { interfaceName="OpenMWNative", interface=api,
    eventHandlers = {
        OpenMWNative_PluginEvent = function(data)
            if type(data) == "table" and data.channel then
                dispatchEvt(data.channel, data.payload)
            end
        end
    },
    engineHandlers={
    onLoad=function() if type(_G.csse)=='table' and type(_G.csse.getVersion)=='function' then local v=_G.csse.getVersion(); local rep=type(_G.csse.execConsole)=='function' and _G.csse.execConsole('csse_ver') or ''; print(string.format('[CSSE:Live] onLoad C-VM SDK=%s | %s', tostring(v), tostring(rep))) end end,
    onLoad=function() if type(_G.csse)=='table' and type(_G.csse.getVersion)=='function' then local v=_G.csse.getVersion(); local rep=type(_G.csse.execConsole)=='function' and _G.csse.execConsole('csse_ver') or ''; print(string.format('[CSSE:Live] onLoad C-VM SDK=%s | %s', tostring(v), tostring(rep))) end end,
    onLoad=function() if type(_G.csse)=='table' and type(_G.csse.getVersion)=='function' then local v=_G.csse.getVersion(); local rep=type(_G.csse.execConsole)=='function' and _G.csse.execConsole('csse_ver') or ''; print(string.format('[CSSE:Live] onLoad C-VM SDK=%s | %s', tostring(v), tostring(rep))) end end,
    onInit=function()
        cmd("SYNC")
        if type(_G.csse) == "table" and type(_G.csse.getVersion) == "function" then
            local v = _G.csse.getVersion()
            local rep = type(_G.csse.execConsole) == "function" and _G.csse.execConsole("csse_ver") or ""
            print(string.format("[CSSE:Live] C-VM SDK=%s | %s", tostring(v), tostring(rep)))
        end
        api.onEvent("csse_mod_vital", function(pay)
            local who, vit, d = tostring(pay or ""):match("^([^|]*)|([^|]+)|([%-%d%.]+)$")
            local dv = tonumber(d) or 0
            if (who == "" or who == "player") and dv ~= 0 then
                local stDyn = types.Actor.stats.dynamic
                local stat = (vit == "magicka" and stDyn.magicka(self)) or (vit == "fatigue" and stDyn.fatigue(self)) or stDyn.health(self)
                if stat then stat.current = math.max(0, math.min(stat.base, stat.current + dv)) end
            end
        end)
        api.onEvent("csse_cast_spell", function(pay)
            local _, sp = tostring(pay or ""):match("^([^|]*)|([^|]+)")
            if sp and sp ~= "" and types.Actor.spells then pcall(function() types.Actor.spells(self):add(sp) end) end
        end)
        api.onEvent("custom_pong", function(pay)
            local cnt = api.incrementPluginConfigInt("OpenMW_NativeBridge", "linkedHandshakes", 1, 0)
            api.setOverlayBanner("Plugins Linked (#" .. tostring(cnt) .. "): " .. tostring(pay or "ok"), 2500)
        end)
        api.onEvent("combat_ack", function(pay)
            local dmg = tonumber(tostring(pay or "0"):match("^([%d%.]+)")) or 0
            local useHs = (api.getPluginConfigInt("OpenMW_NativeBridge", "cfgHitstop", 1) == 1)
            local useRb = (api.getPluginConfigInt("OpenMW_NativeBridge", "cfgRumble", 1) == 1)
            if dmg >= 15 then
                if useHs then
                    savedFpsCap = api.getRenderMetrics().targetFps
                    api.setTargetFps(22)
                    hitstopTimer = 0.045
                    api.beep(135, 45)
                end
                if useRb then api.rumble(0.85, 0.85, 140) end
            elseif useRb then
                api.rumble(0.35, 0.35, 75)
            end
        end)
        api.onEvent("lua_eval", function(pay)
            api.execLua(pay)
        end)
        api.onEvent("physics_impact", function(pay)
            api.rumble(0.4, 0.4, 70)
            api.setOverlayBanner("Physics Impact: " .. tostring(pay or ""), 1600)
        end)
        api.onEvent("milestone_reached", function(pay)
            api.beep(620, 60)
            api.setOverlayBanner(tostring(pay or "MILESTONE!"), 3000)
        end)
        api.onEvent("achievement_unlocked", function(pay)
            api.beep(740, 55); api.beep(980, 75)
            api.setOverlayBanner("ACHIEVEMENT: " .. tostring(pay or "UNLOCKED"), 3800)
            ui.showMessage("[Achievement Unlocked] " .. tostring(pay or ""))
        end)
        local okI, ifaces = pcall(require, 'openmw.interfaces')
        if okI and ifaces and ifaces.Combat and ifaces.Combat.addOnHitHandler then
            ifaces.Combat.addOnHitHandler(function(attack)
                if attack and attack.successful and api.getPluginValue("customPluginActive") == "1" then
                    local dmg = (attack.damage and attack.damage.health) or 0
                    local hp = (types and types.Actor and types.Actor.stats.dynamic.health(selfObj).current) or 100
                    local lethal = (hp - dmg <= 0) and 1 or 0
                    api.sendPluginCommand("combat_hit", string.format("%.1f|%d", tonumber(dmg) or 0, lethal))
                end
            end)
        end
        local prevCrash = api.getPluginValue("prevCrashInfo")
        if prevCrash ~= "" then
            api.setOverlayBanner("Previous Crash Trapped: " .. prevCrash, 4500)
            ui.showMessage("[OpenMW_NativeLoader] Previous crash trapped: " .. prevCrash .. " (see OpenMW_CrashGuard.prev.log)")
        end
        if api.getPluginValue("customPluginActive") == "1" then
            api.sendPluginCommand("custom_ping", "bridge_init")
        end
    end,
    onUpdate=function(dt)
        api.beginProfile("OpenMW_NativeBridge.onUpdate")
        local step = dt or 0.016
        local wm = api.getWindowMetrics()
        if api.getPluginConfigInt("OpenMW_NativeBridge", "cfgAltTab", 1) == 1 and wm.width > 0 and not wm.focused then
            if altTabSavedFps == nil then
                altTabSavedFps = api.getRenderMetrics().targetFps
                api.setTargetFps(30)
            end
        elseif altTabSavedFps ~= nil then
            api.setTargetFps(altTabSavedFps)
            altTabSavedFps = nil
        end
        if hitstopTimer > 0 then
            hitstopTimer = hitstopTimer - step
            if hitstopTimer <= 0 then
                hitstopTimer = 0
                api.setTargetFps(savedFpsCap)
            end
        end
        local hpStat = types and types.Actor and types.Actor.stats.dynamic.health(selfObj)
        if api.getPluginConfigInt("OpenMW_NativeBridge", "cfgHeartbeat", 1) == 1 and hpStat and hpStat.base > 0 and hpStat.current > 0 and (hpStat.current / hpStat.base) < 0.25 then
            hbTimer = hbTimer + step
            if hbTimer >= 1.4 then
                hbTimer = 0
                api.rumble(0.28, 0.28, 65)
            end
        else
            hbTimer = 0
        end
        saveTimer = saveTimer + step
        local c = selfObj.cell
        local cname = c and (c.name ~= "" and c.name or c.region) or ""
        if cname ~= "" and cname ~= lastCell then
            local first = (lastCell == "")
            lastCell = cname
            if not first and saveTimer >= 600 then
                saveTimer = 0
                cmd("BACKUP_SAVE")
                api.setOverlayBanner("Auto-Backed Up Latest .omwsave", 2400)
            elseif not first then
                api.setOverlayBanner("Entering: " .. cname, 2000)
            end
            if api.getPluginValue("customPluginActive") == "1" then
                api.sendPluginCommand("cell_changed", cname)
            end
        end
        if selfObj and selfObj.position and api.getPluginValue("physEngineActive") == "1" then
            local p = selfObj.position
            local yaw = selfObj.rotation and selfObj.rotation:getYaw() or 0
            local physPayload = string.format("%.1f|%.1f|%.1f|%.2f", p.x, p.y, p.z, yaw); if physPayload ~= api._lastPhysPayload then api._lastPhysPayload = physPayload; api.sendPluginCommand("PHYS_PLAYER", physPayload) end
        end
        api.endProfile("OpenMW_NativeBridge.onUpdate")
    end,
    onKeyPress=function(k)
        if k.code == input.KEY.F4 then
            local slot = (api.getPluginConfigInt("OpenMW_NativeBridge", "cfgSlot", 0) % 4) + 1
            api.setPluginConfigInt("OpenMW_NativeBridge", "cfgSlot", slot)
            local keys = { "cfgHitstop", "cfgRumble", "cfgAltTab", "cfgHeartbeat" }
            local names = { "Impact Hitstop", "Combat Rumble", "Alt-Tab 30FPS Saver", "Low-HP Heartbeat" }
            local cur = api.getPluginConfigInt("OpenMW_NativeBridge", keys[slot], 1)
            local nxt = (cur == 1) and 0 or 1
            api.setPluginConfigInt("OpenMW_NativeBridge", keys[slot], nxt)
            api.beep(nxt == 1 and 720 or 420, 55)
            api.setOverlayBanner(string.format("[F4 Setting] %s: %s", names[slot], nxt == 1 and "ON" or "OFF"), 2800)
        elseif k.code == input.KEY.F3 then
            local idx = (api.getPluginConfigInt("OpenMW_NativeBridge", "quickActionIdx", 0) % 4) + 1
            api.setPluginConfigInt("OpenMW_NativeBridge", "quickActionIdx", idx)
            if idx == 1 then
                local dlls = table.concat(api.getLoadedPlugins(), ", ")
                api.setOverlayBanner("[F5 1/4] Plugins: " .. (dlls ~= "" and dlls or "none"), 3000)
            elseif idx == 2 then
                api.sendPluginCommand("custom_ping", "f5_quick_ping")
            elseif idx == 3 then
                api.startTelemetryRecording()
                api.setOverlayBanner("[F5 3/4] Telemetry Recording STARTED (F11 to stop)", 2800)
            else
                api.reloadPlugins()
                api.setOverlayBanner("[F5 4/4] Hot-Reloading Native C++ Plugins...", 2800)
            end
            api.beep(540, 50)
        elseif k.code == input.KEY.F6 then
            local cs = api.getCareerStats()
            local summary = string.format("Kills: %d | Best Hit: %d DMG | Cells: %d | Sessions: %d", cs.kills, cs.bestHit, cs.cells, cs.sessions)
            api.beep(660, 65)
            api.setOverlayBanner(summary, 3500)
            ui.showMessage("[Career Stats] " .. summary)
        elseif k.code == input.KEY.F8 then
            local x=st(); api.beep(780,75)
            ui.showMessage(string.format("[Native] Base=%s | %sx%s | RAM=%sMB", tostring(x.exeBase), tostring(x.winW), tostring(x.winH), tostring(x.ramMB)))
        end
    end,
    onConsoleCommand=function(mode, c)
        if type(c) == "string" and c:sub(1, 5):lower() == "csse_" and type(_G.csse) == "table" and type(_G.csse.execConsole) == "function" then
            local rep = _G.csse.execConsole(c)
            if rep and rep ~= "" then ui.showMessage(rep) end
            return
        end
        if c == "omwse_diag" then
            if api.getPluginValue("customPluginActive") == "1" then
                api.sendPluginCommand("custom_ping", "diag_ping")
            end
            local x=st(); local w=api.getWindowMetrics(); local sys=api.getSystemStats()
            local sess = api.getPluginValue("customPluginSessions")
            local pings = api.getPluginValue("customPluginPings")
            local msg=string.format("[OpenMW_NativeLoader v2.0.0] Loaded=%s Base=%s Res=%dx%d RAM=%dMB Sessions=%s Pings=%s", tostring(x.loaded), tostring(x.exeBase), w.width, w.height, sys.ramMB, sess ~= "" and sess or "0", pings ~= "" and pings or "0")
            ui.showMessage(msg); api.setOverlayBanner("DIAGNOSTIC OK - " .. sys.ramMB .. "MB RAM", 2500)
        end
    end
}}
