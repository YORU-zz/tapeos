/* algo.c -- famous algorithms library for SmallC.
   Library part only: no main, no I/O.  Include it from
   your own program:

       #include "ALGO.C"

   That takes every section.  SCI allows only 16
   functions per program (SCC 24), so a program that
   needs only some sections selects them first:

       #define ALGO_SELECT
       #define ALGO_SORT
       #define ALGO_SEARCH
       #include "ALGO.C"

   Sections: ALGO_SORT, ALGO_SEARCH, ALGO_STRING,
   ALGO_GRAPH, ALGO_NUM, ALGO_CODEC.
   Samples: ALGOSAMP.C (sort/search),
   ALGOSAM2.C (string/graph), ALGOSAM3.C
   (numeric/codec).  See
   docs/algorithms.md for the full matrix, the empty
   cells and their reasons.  Compression/cipher here
   are teaching versions only (RLE, XOR, Caesar);
   practical tool sets are separate later work and
   may reuse this file's encode/decode pairs.

   Conventions: arrays are int arrays passed by
   pointer with an explicit length; graphs are
   adjacency matrices g[from*n+to] (0 = no edge,
   otherwise the weight); byte buffers are char
   arrays with an explicit length.  Nothing here
   allocates memory: work areas belong to the caller.
   int is 16 bit, so keep values inside +-32767. */

#ifndef ALGO_SELECT
#define ALGO_SORT
#define ALGO_SEARCH
#define ALGO_STRING
#define ALGO_GRAPH
#define ALGO_NUM
#define ALGO_CODEC
#endif

#ifdef ALGO_SORT
/* Bubble sort: swap neighbours until a pass is clean.
   O(n^2), stable, in place. */
int abubble(int *a, int n)
{
    int i, j, t, swapped;
    for (i = 0; i < n - 1; i++) {
        swapped = 0;
        for (j = 0; j < n - 1 - i; j++) {
            if (a[j] > a[j + 1]) {
                t = a[j]; a[j] = a[j + 1]; a[j + 1] = t;
                swapped = 1;
            }
        }
        if (!swapped)
            return 0;
    }
    return 0;
}

/* Insertion sort: grow a sorted head one card at a
   time.  O(n^2) worst, O(n) on nearly sorted input,
   stable, in place. */
int ainsert(int *a, int n)
{
    int i, j, key;
    for (i = 1; i < n; i++) {
        key = a[i];
        j = i - 1;
        while (j >= 0 && a[j] > key) {
            a[j + 1] = a[j];
            j--;
        }
        a[j + 1] = key;
    }
    return 0;
}

/* Quick sort over a[lo..hi] inclusive, middle pivot.
   O(n log n) average, O(n^2) worst, not stable. */
int aquick(int *a, int lo, int hi)
{
    int i, j, pivot, t;
    if (lo >= hi)
        return 0;
    pivot = a[(lo + hi) / 2];
    i = lo;
    j = hi;
    while (i <= j) {
        while (a[i] < pivot)
            i++;
        while (a[j] > pivot)
            j--;
        if (i <= j) {
            t = a[i]; a[i] = a[j]; a[j] = t;
            i++;
            j--;
        }
    }
    aquick(a, lo, j);
    aquick(a, i, hi);
    return 0;
}

/* Merge sort over a[lo..hi] inclusive; tmp is a work
   array of at least hi+1 ints.  O(n log n) always,
   stable, needs the extra array. */
int amerge(int *a, int *tmp, int lo, int hi)
{
    int mid, i, j, k;
    if (lo >= hi)
        return 0;
    mid = (lo + hi) / 2;
    amerge(a, tmp, lo, mid);
    amerge(a, tmp, mid + 1, hi);
    i = lo;
    j = mid + 1;
    k = lo;
    while (i <= mid && j <= hi) {
        if (a[i] <= a[j]) {
            tmp[k] = a[i];
            i++;
        } else {
            tmp[k] = a[j];
            j++;
        }
        k++;
    }
    while (i <= mid) {
        tmp[k] = a[i];
        i++;
        k++;
    }
    while (j <= hi) {
        tmp[k] = a[j];
        j++;
        k++;
    }
    for (k = lo; k <= hi; k++)
        a[k] = tmp[k];
    return 0;
}
#endif

#ifdef ALGO_SEARCH
/* Linear search: first index of key, or -1.  O(n),
   works on any order. */
int alinear(int *a, int n, int key)
{
    int i;
    for (i = 0; i < n; i++) {
        if (a[i] == key)
            return i;
    }
    return -1;
}

/* Binary search: index of key in a sorted array,
   or -1.  O(log n); the array must be sorted. */
int abinary(int *a, int n, int key)
{
    int lo, hi, mid;
    lo = 0;
    hi = n - 1;
    while (lo <= hi) {
        mid = (lo + hi) / 2;
        if (a[mid] == key)
            return mid;
        if (a[mid] < key)
            lo = mid + 1;
        else
            hi = mid - 1;
    }
    return -1;
}
#endif

#ifdef ALGO_STRING
/* Knuth-Morris-Pratt search: first index of pat in
   text (both NUL terminated, pat at most 32 chars),
   or -1.  O(n+m): the failure table pi[] says how
   much of the pattern survives a mismatch, so the
   text index never moves backwards. */
int akmp(char *text, char *pat)
{
    int pi[32];
    int m, i, j, k;
    m = 0;
    while (pat[m])
        m++;
    if (m == 0 || m > 32)
        return -1;
    pi[0] = 0;
    k = 0;
    for (i = 1; i < m; i++) {
        while (k > 0 && pat[i] != pat[k])
            k = pi[k - 1];
        if (pat[i] == pat[k])
            k++;
        pi[i] = k;
    }
    j = 0;
    for (i = 0; text[i]; i++) {
        while (j > 0 && text[i] != pat[j])
            j = pi[j - 1];
        if (text[i] == pat[j])
            j++;
        if (j == m)
            return i - m + 1;
    }
    return -1;
}
#endif

#ifdef ALGO_GRAPH
/* Breadth-first search on an n-node adjacency matrix
   (n at most 32).  dist[v] = hops from s, -1 if
   unreachable.  Explores level by level via a queue. */
int abfs(int *g, int n, int s, int *dist)
{
    int q[32];
    int head, tail, v, to;
    for (v = 0; v < n; v++)
        dist[v] = -1;
    head = 0;
    tail = 0;
    q[tail] = s;
    tail++;
    dist[s] = 0;
    while (head < tail) {
        v = q[head];
        head++;
        for (to = 0; to < n; to++) {
            if (g[v * n + to] && dist[to] < 0) {
                dist[to] = dist[v] + 1;
                q[tail] = to;
                tail++;
            }
        }
    }
    return 0;
}

/* Depth-first search, recursive.  vis[v] = visit
   order starting at 1, 0 if unreached.  Caller zeroes
   vis and passes order 1; returns the next order. */
int adfs(int *g, int n, int v, int *vis, int order)
{
    int to;
    vis[v] = order;
    order++;
    for (to = 0; to < n; to++) {
        if (g[v * n + to] && !vis[to])
            order = adfs(g, n, to, vis, order);
    }
    return order;
}

/* Dijkstra shortest paths on a weighted adjacency
   matrix (weights positive, n at most 32).
   dist[v] = cheapest cost from s, -1 if unreachable.
   Each round settles the cheapest unsettled node. */
int adijk(int *g, int n, int s, int *dist)
{
    int done[32];
    int i, v, to, best;
    for (i = 0; i < n; i++) {
        dist[i] = -1;
        done[i] = 0;
    }
    dist[s] = 0;
    for (i = 0; i < n; i++) {
        v = -1;
        best = 0;
        for (to = 0; to < n; to++) {
            if (!done[to] && dist[to] >= 0 &&
                (v < 0 || dist[to] < best)) {
                v = to;
                best = dist[to];
            }
        }
        if (v < 0)
            return 0;
        done[v] = 1;
        for (to = 0; to < n; to++) {
            if (g[v * n + to] && !done[to]) {
                if (dist[to] < 0 ||
                    dist[v] + g[v * n + to] < dist[to])
                    dist[to] = dist[v] + g[v * n + to];
            }
        }
    }
    return 0;
}
#endif

#ifdef ALGO_NUM
/* Euclid's algorithm: greatest common divisor.
   The oldest algorithm in this file (c. 300 BC). */
int agcd(int a, int b)
{
    int t;
    if (a < 0)
        a = -a;
    if (b < 0)
        b = -b;
    while (b) {
        t = a % b;
        a = b;
        b = t;
    }
    return a;
}

/* Sieve of Eratosthenes: primes up to n (n at most
   120) into out[], returns how many.  Cross out the
   multiples of each prime that survives. */
char amark[121];

int asieve(int n, int *out)
{
    int i, j, count;
    if (n > 120)
        n = 120;
    for (i = 0; i <= n; i++)
        amark[i] = 0;
    count = 0;
    for (i = 2; i <= n; i++) {
        if (!amark[i]) {
            out[count] = i;
            count++;
            for (j = i * i; j <= n; j = j + i)
                amark[j] = 1;
        }
    }
    return count;
}

/* Binary exponentiation: base^exp (exp >= 0) in
   O(log exp) multiplications, squaring each step. */
int apow(int base, int exp)
{
    int r;
    r = 1;
    while (exp > 0) {
        if (exp & 1)
            r = r * base;
        base = base * base;
        exp = exp >> 1;
    }
    return r;
}
#endif

#ifdef ALGO_CODEC
/* Run-length encoding, teaching version: pairs of
   (count, byte), count 1..255.  arle_enc returns the
   encoded length (worst case 2*len: out must hold
   that), arle_dec is its exact inverse and returns
   the decoded length.  Good on runs, bad on noise:
   that trade-off is the lesson. */
int arle_enc(char *in, int len, char *out)
{
    int i, j, run;
    i = 0;
    j = 0;
    while (i < len) {
        run = 1;
        while (i + run < len && in[i + run] == in[i] &&
               run < 255)
            run++;
        out[j] = run;
        out[j + 1] = in[i];
        j = j + 2;
        i = i + run;
    }
    return j;
}

int arle_dec(char *in, int len, char *out)
{
    int i, j, k;
    j = 0;
    for (i = 0; i + 1 < len; i = i + 2) {
        for (k = 0; k < in[i]; k++) {
            out[j] = in[i + 1];
            j++;
        }
    }
    return j;
}

/* XOR cipher in place: encode and decode are the
   same operation with the same key byte, because
   (x ^ k) ^ k = x.  Teaching only: one key byte is
   trivially broken by frequency analysis. */
int axor(char *buf, int len, int key)
{
    int i;
    for (i = 0; i < len; i++)
        buf[i] = buf[i] ^ key;
    return 0;
}

/* Caesar cipher in place, letters only.  Decode is
   encode with the negated shift: acaesar(b,n,-3)
   undoes acaesar(b,n,3).  Teaching only. */
int acaesar(char *buf, int len, int shift)
{
    int i, c, s;
    s = shift % 26;
    if (s < 0)
        s = s + 26;
    for (i = 0; i < len; i++) {
        c = buf[i];
        if (c >= 'a' && c <= 'z')
            buf[i] = 'a' + (c - 'a' + s) % 26;
        else if (c >= 'A' && c <= 'Z')
            buf[i] = 'A' + (c - 'A' + s) % 26;
    }
    return 0;
}
#endif
