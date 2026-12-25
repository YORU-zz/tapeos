// HELLO.RS - Tiny Rust sample.
fn fib(n: i32) -> i32 {
    if n < 2 { n } else { fib(n-1) + fib(n-2) }
}
fn shout(s: &String) -> usize { s.len() }
fn push_bang(s: &mut String) { s.push_str("!"); }
fn take(s: String) { println!("took {}", s); }
fn divide(a: i32, b: i32) -> Result<i32, String> {
    if b == 0 { Err(String::from("div by zero")) }
    else { Ok(a / b) }
}
fn run() -> Result<i32, String> {
    Ok(divide(84, 2)? + 1)
}
struct Point { x: i32, y: i32 }
impl Point {
    fn dist2(&self) -> i32 { self.x*self.x + self.y*self.y }
    fn shift(&mut self, dx: i32) { self.x += dx; }
}
fn main() {
    println!("hello from Tiny Rust");
    println!("fib(10)={}", fib(10));
    let mut msg = String::from("borrow me");
    println!("len={}", shout(&msg));
    push_bang(&mut msg);
    println!("{}", msg);
    let copy = msg.clone();
    take(msg);
    println!("clone kept {}", copy);
    let mut v = vec![3, 1, 2]; v.push(4); v.sort();
    println!("vec={:?}", v);
    let mut sum = 0;
    for x in &v { sum += *x; }
    println!("sum={}", sum);
    match Some(41) { Some(n) => println!("some {}", n+1),
        None => println!("none"), }
    match divide(1, 0) { Ok(n) => println!("ok {}", n),
        Err(e) => println!("err {}", e), }
    println!("run={:?}", run());
    let mut p = Point { x: 3, y: 4 };
    p.shift(1);
    println!("point dist2={}", p.dist2());
    let add = |a: i32, b: i32| a + b;
    println!("closure={}", add(20, 22));
    let mut stack = vec![1, 2, 3];
    while let Some(n) = stack.pop() { print!("{} ", n); }
    println!();
    println!("done");
}
