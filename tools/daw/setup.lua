-- REAPER: проект с треком, входным шумом и плагином IRLoader. Ждёт флаг save.flag и сохраняет проект.
local dir = "Z:\\repo\\IRLoader\\build\\daw\\"
local log = io.open(dir .. "setup.log", "w")
local function say(s) log:write(s .. "\n"); log:flush() end

reaper.InsertTrackAtIndex(0, true)
local tr = reaper.GetTrack(0, 0)
reaper.SetOnlyTrackSelected(tr)
reaper.SetEditCurPos(0, false, false)
say("insert media: " .. tostring(reaper.InsertMedia(dir .. "input.wav", 0)))
local fx = reaper.TrackFX_AddByName(tr, "VST3:IRLoader", false, -1)
say("fx index: " .. tostring(fx))
if fx >= 0 then
  local _, name = reaper.TrackFX_GetFXName(tr, fx, "")
  say("fx name: " .. name)
  reaper.TrackFX_Show(tr, fx, 3)
end
reaper.GetSetProjectInfo(0, "RENDER_SRATE", 48000, true)
reaper.GetSetProjectInfo(0, "RENDER_CHANNELS", 2, true)
reaper.GetSetProjectInfo(0, "RENDER_BOUNDSFLAG", 1, true)
reaper.GetSetProjectInfo_String(0, "RENDER_FILE", dir .. "out", true)
reaper.GetSetProjectInfo_String(0, "RENDER_PATTERN", "render_$project", true)
say("ready")

local function loop()
  local f = io.open(dir .. "save.flag", "r")
  if f then
    f:close(); os.remove(dir .. "save.flag")
    reaper.Main_SaveProjectEx(0, dir .. "session.rpp", 0)
    say("saved")
  end
  local r = io.open(dir .. "render.flag", "r")
  if r then
    r:close(); os.remove(dir .. "render.flag")
    reaper.Main_OnCommand(41824, 0)
    say("render requested")
  end
  reaper.defer(loop)
end
loop()
