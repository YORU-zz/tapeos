% HELLO.OZ - Tiny Oz sample: dataflow
% variables, thread, port/stream, case,
% cell, records and recursion.
local Fib Squares in
   fun {Fib N}
      if N < 2 then N
      else {Fib N-1} + {Fib N-2} end
   end
   {Show "hello from Tiny Oz"}
   {Show fib10({Fib 10})}
   Squares = {Map [1 2 3 4 5]
              fun {$ X} X*X end}
   {Show squares(Squares)}
   {Show sum({FoldL Squares
               fun {$ A X} A+X end 0})}
end
local X Y Done in
   thread
      Y = X + 1
      {Show dataflow(Y)}
      Done = unit
   end
   {Show waiting}
   X = 41
   {Wait Done}
end
local S P in
   {NewPort S P}
   thread
      for M in S do {Show stream(M)} end
   end
   {Send P 10}
   {Send P 20}
   {Send P 30}
   {Delay 1}
   {ClosePort P}
end
local C in
   C = {NewCell 0}
   for I in 1..5 do C := @C + I end
   {Show cell(@C)}
end
local P in
   P = point(x:3 y:4)
   case P
   of point(x:X y:Y) then
      {Show point(X Y)}
   else {Show other}
   end
end
{Show done}
