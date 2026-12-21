/* STRUCT.C - struct/union, function-like macros,
   conditional compilation and sizeof (2026-12-21).
   Compile with SCC or run with SCI; both give the
   same result. */
#define SQR(x) ((x) * (x))
#define MAX(a, b) ((a) > (b) ? (a) : (b))

struct Point {
    int x;
    int y;
};

struct Rect {
    struct Point p1;
    struct Point p2;
    char tag;
};

union Word {
    int i;
    char c[2];
};

struct Node {
    int v;
    struct Node *next;
};

struct Point gp;
struct Point pts[3];
union Word gw;

int area(struct Rect *r)
{
    return (r->p2.x - r->p1.x) * (r->p2.y - r->p1.y);
}

int main()
{
    struct Rect r;
    struct Node a;
    struct Node b;
    struct Node *np;
    union Word w;
    int i;
    int sum;

    gp.x = 3;
    gp.y = 4;
    printf("gp %d %d sqr %d\n", gp.x, gp.y, SQR(gp.x + 1));

    for (i = 0; i < 3; i++) {
        pts[i].x = i;
        pts[i].y = i * 10;
    }
    sum = 0;
    for (i = 0; i < 3; i++)
        sum = sum + pts[i].y;
    printf("pts sum %d max %d\n", sum, MAX(sum, 25));

    r.p1 = gp;
    r.p2.x = 7;
    r.p2.y = 9;
    r.tag = 'R';
    printf("area %d tag %c\n", area(&r), r.tag);

    a.v = 1;
    b.v = 2;
    a.next = &b;
    b.next = NULL;
    sum = 0;
    np = &a;
    while (np != NULL) {
        sum = sum + np->v;
        np = np->next;
    }
    printf("list sum %d\n", sum);

    w.i = 0x4241;
    gw = w;
    printf("union %c%c %d\n", gw.c[0], gw.c[1], gw.i);

    printf("sizeof Point %d Rect %d Word %d\n",
           sizeof(struct Point), sizeof(struct Rect),
           sizeof(union Word));
    printf("sizeof gp %d pts %d r.p1 %d str %d\n",
           sizeof(gp), sizeof(pts), sizeof(r.p1),
           sizeof("abc"));

#ifdef __SCC__
    printf("built by SCC\n");
#endif
#ifdef __SCI__
    printf("run by SCI\n");
#endif
#ifndef NOPE
    printf("ifdef ok\n");
#endif
    return 0;
}
