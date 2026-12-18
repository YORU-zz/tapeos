import sys
def fib(n):
    if n < 2:
        return n
    return fib(n - 1) + fib(n - 2)
print("hello Tiny Python")
print("argv", sys.argv)
print("fib(10) =", fib(10))
xs = [3, 1, 2]
xs.append(5)
print("sorted", sorted(xs))
for i in range(3):
    print(i)
