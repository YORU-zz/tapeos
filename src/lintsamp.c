/* LINTSMP.C - LINT sample: every diagnostic
 * below is intentional.  Run: g 4000 LINTSMP.C */
#include "stdio.h"

static int helper(int x)
{
    if (x = 3)
        return x;
    return 0;
}

int unused_fn(void)
{
    char buf[8];
    gets(buf);
    strcpy(buf, "x");
    return 1;
}

int main(void)
{
    int y;
    y = helper(1);
    y = mystery(y);
    printf("%d\r\n", y);
    return 0;
}
