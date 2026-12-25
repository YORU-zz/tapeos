-- HELLO.LUA: Tiny Lua sample
local function fib(n)
  if n < 2 then return n end
  return fib(n - 1) + fib(n - 2)
end
print("hello Tiny Lua")
print("fib(10) =", fib(10))
local t = {3, 1, 2, name = "lua"}
table.sort(t)
print("sorted", table.concat(t, "-"), t.name, #t)
for i, v in ipairs(t) do
  print(i, v)
end
print("concat", "x" .. 1 + 2, type(t), tostring(nil))
if arg[1] then print("arg1", arg[1]) end
