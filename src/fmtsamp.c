/* FMTSMP.C - FMT sample: deliberately
   unformatted.  Run: g 4000 FMTSMP.C
   The output is the same program, laid out. */
#include "stdio.h"
int helper(int a,int b){if(a>b){return a;}else{return b;}}
int main(){int i;int s;s=0;
for(i=0;i<10;i++){s+=helper(i,i+1);}
printf("%d\n",s);return 0;}
