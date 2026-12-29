#!/bin/sh
# Run from the source directory with sh tests/functions.sh [path-to-post].
set -eu
post=${1:-./post}
tmp=$(mktemp -d "${TMPDIR:-/tmp}/post-functions.XXXXXX")
trap 'rm -rf "$tmp"' EXIT

cat > "$tmp/defs" <<'END'
square(x) = x*x
scale(x,y) = x*y + offset
cost(x) = scale(square(x), 2)
sample(w,t) = w(t)
ramp(v) = {0,0; 1,v; 2,2*v;}
distance(a,b) = mag(a-b)
readx(t) = x+t
outer(x) = readx(1)+x
END

cat > "$tmp/use" <<'END'
x=11
y=3
offset=4
pr square(3), x, y, cost(2)
pr "square", +square(-2), outer(4)
offset=1
pr cost(2), scale(-1,1)
pr distance(3,4i), square(2k)*1u
w=ramp(4)
pr sample(w,1.5), sample(w,0), w(1)
pr sample(w+w,0.5)
square(n)=n+1
pr cost(2), square(6), x, y
END

cat > "$tmp/expected" <<'END'
9 11 3 12
square 4 16
9 0
5 4
6 0 4
4
7 7 11 3
END

"$post" "$tmp/defs" "$tmp/use" </dev/null > "$tmp/out" 2> "$tmp/err"
if test -s "$tmp/err"; then
    cat "$tmp/err" >&2
    exit 1
fi
diff -u "$tmp/expected" "$tmp/out"

# Post reports errors on stderr and continues with the next input file.
reject() {
    printf '%s\n' "$1" > "$tmp/bad"
    "$post" "$tmp/defs" "$tmp/bad" </dev/null > "$tmp/out" 2> "$tmp/err"
    grep -Fq "$2" "$tmp/err" || {
        echo "Expected '$2' for '$1'" >&2
        cat "$tmp/err" >&2
        exit 1
    }
}

reject 'f(x,x)=x' 'expected distinct parameter names'
reject 'f(+x)=x' 'expected distinct parameter names'
reject 'f(x+1)=x' 'expected distinct parameter names'
reject 'pr square(2,3)' 'wrong number of arguments to square'
reject 'pr scale(2)' 'wrong number of arguments to scale'
reject 'square=3' 'cannot assign to function square'
reject 'f(x)=g(x)
g(x)=f(x)
pr f(2)' 'recursive call to f'
reject 'f(x)=1/x
pr f(0)' 'division by zero'
reject 'v=2
v(t)=t' 'cannot redefine variable as function v'
reject 'pr unknown(1)' 'undefined function unknown'
