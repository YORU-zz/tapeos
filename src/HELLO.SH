#!/bin/sh
# TASH sample: POSIX sh subset
name=${1:-world}
echo "hello $name"
for i in 1 2 3; do
  echo "count $i"
done
if test "$name" = world; then
  echo "default name"
else
  echo "named: $name"
fi
total=$((6 * 7))
echo "6*7=$total"
# external command via PATHRUN (needs EMM; the
# uppercase name misses the echo builtin)
ECHO external-ok || echo "(external exec unavailable)"
