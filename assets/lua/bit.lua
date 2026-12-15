local bit = bit or bit32

-- If running Lua 5.3+, define our own table using native ops.
-- The operators are compiled from strings since luau can't parse them.
if not bit then
  local compile = loadstring or load
  local function op(code)
    return compile("return function(a, b) return " .. code .. " end")()
  end
  bit = {}
  bit.band   = op("a & b")
  bit.bor    = op("a | b")
  bit.bxor   = op("a ~ b")
  bit.lshift = op("a << b")
  bit.rshift = op("a >> b")
  bit.bnot   = op("~a")
end

return bit
