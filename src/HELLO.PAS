program Hello;
var i, total: integer;
function Twice(n: integer): integer;
begin
  Twice := n * 2
end;
begin
  total := 0;
  for i := 1 to 10 do total := total + i;
  writeln('TOTAL=', total);
  writeln('TWICE=', Twice(total));
  if total = 55 then writeln('OK') else writeln('NG')
end.
