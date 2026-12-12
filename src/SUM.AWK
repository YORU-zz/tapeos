BEGIN { FS=","; print "start" }
NR > 1 { s += $2; n++; if ($2 >= 200) print $1, $2 }
END { print "total", s, "count", n, "avg", s / n }
