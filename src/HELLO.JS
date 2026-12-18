function fib(n) {
  if (n < 2) return n;
  return fib(n - 1) + fib(n - 2);
}
console.log("hello Tiny PocketJS");
console.log("args", args);
console.log("fib(10) =", fib(10));
let xs = [3, 1, 2];
xs.push(5);
console.log("xs", xs, xs.join("-"));
for (let i = 0; i < 3; i++) {
  console.log(i);
}
