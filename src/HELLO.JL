# HELLO.JL - Tiny Julia sample
println("HELLO, JULIA!")
function fib(n)
    if n < 2
        return n
    end
    return fib(n - 1) + fib(n - 2)
end
println("fib(3) = $(fib(3))")
describe(x::Int) = "Int $x"
describe(x::String) = "String $x"
describe(x) = "other"
println(describe(42))
println(describe("julia"))
struct Point
    x
    y
end
p = Point(3, 4)
println(p, " norm2=", p.x * p.x + p.y * p.y)
println([i * i for i in 1:5])
println(map(x -> x + 1, [1, 2, 3]))
println(sum(1:10))
for i in 1:3
    println("i=$i")
end
