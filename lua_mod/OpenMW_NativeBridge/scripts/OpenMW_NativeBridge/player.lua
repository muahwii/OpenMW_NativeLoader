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
local api = {
    version = 2,
    isLoaded = function() return st().loaded == true end,
    getState = st,
    getClipboard = function() return st().clipboard or "" end,
    getExeBase = function() return st().exeBase or "0x0" end, getQpcMicros = function() return tonumber(st().qpcUs) or 0 end, getMouseVelocity = function() local x=st(); return { dx=tonumber(x.mouseDx) or 0, dy=tonumber(x.mouseDy) or 0, peakSpeed=tonumber(x.mousePeakSpd) or 0 } end,
    setClipboard = function(t) if type(t) == "string" then cmd("CLIP|" .. t:gsub("[\r\n]", " ")) end end,
    beep = function(f, ms) cmd(string.format("BEEP|%d|%d", f or 650, ms or 60)) end,
    flashWindow = function() cmd("FLASH") end,
    requestReadBytes = function(rva, len) cmd(string.format("READMEM|%s|%d", tostring(rva), len or 4)) end,
    requestScan = function(pat) cmd("SCAN|" .. tostring(pat)) end,
    reloadBridge = function() cmd("RELOAD") end
}
local ui = require('openmw.ui')
local input = require('openmw.input')
return { interfaceName="OpenMWNative", interface=api, engineHandlers={
    onInit=function() cmd("SYNC") end,
    onKeyPress=function(k) if k.code == input.KEY.F8 then local x=st(); api.beep(780,75); ui.showMessage(string.format("[Native] Base=%s | Clip='%s'", tostring(x.exeBase), tostring(x.clipboard))) end end
}}