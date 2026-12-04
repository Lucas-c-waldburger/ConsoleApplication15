global player : string

local multiplier = 2

local function foo(value : number, bonus)
    global score = 100
    local foo_result = value * multiplier

    if foo_result > 200 then
        foo_result = 200
    else
        local score = "yep"
        foo_result = 0
    end

    return foo_result
end

global function bar()
    local bar_result = foo(3, 12)
    while (bar_result > 0) do
        bar_result = bar_result - 1
    end
end