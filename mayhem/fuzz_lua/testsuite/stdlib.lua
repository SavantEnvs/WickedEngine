local t = {}
for i = 1, 50 do t[#t+1] = string.format("%03d:%s", i, ("x"):rep(i % 7)) end
table.sort(t, function(a, b) return a > b end)
local s = table.concat(t, ",")
local n = 0
for w in s:gmatch("(%d+):") do n = n + tonumber(w) end
local co = coroutine.wrap(function(a) while true do a = coroutine.yield(a * 2) end end)
co(1); co(2)
local ok, err = pcall(function() error({code = 1}) end)
assert(not ok and err.code == 1)
print(utf8.char(72, 228, 8364), math.floor(3.7), string.pack and #string.pack("i4", 7))
setmetatable(t, {__index = function(_, k) return k end, __len = function() return 99 end})
return #t + n
