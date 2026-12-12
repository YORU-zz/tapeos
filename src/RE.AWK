/^a/ { print "A:", $0 }
$0 ~ /[0-9][0-9]*$/ { print "num-end", NR }
{ for (i = 1; i <= NF; i++) printf = printf $i "|" }
END { print printf; print length("hello"), substr("hello", 2, 3), int("42x") }
