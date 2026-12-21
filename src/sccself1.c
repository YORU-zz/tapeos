/* SCCSELF1: preprocessor and lexer. Source -> TK token file.
   Identifiers are interned; the name dictionary is in the trailer. */
#define NB (Y+2368)
#define SB (Y+2380)
#ifdef __SCC__
#define long int
#endif
#define K peek
#define W poke
#define C peek(P)
#define R return 0;
#define L lx();
#define E r(
#define I if(
#define H while(
#define J else
#define Q >>15)
#define GB (Y+2502)
int z[28],S,O,Y,ep,t,y,l,g,P,x,a,b,c,d,A,on,cd,mc,nn;
#ifdef __SCC__
#else
char*mmap();int peek(long a){return((unsigned char*)a)[0];}int poke(long a,int v){((unsigned char*)a)[0]=v;return v;}int rd(long a){return peek(a)|(peek(a+1)<<8);}int wr(long a,int v){poke(a,v);poke(a+1,v>>8);return v;}int open();int read();int write();int close();int lseek();int fread(long n,long a,int m){int f,s;f=open(n,0);if(f<0)return -1;s=lseek(f,0,2);if(s>m){close(f);return -1;}lseek(f,0,0);read(f,a,s);close(f);return s;}int fsave(long n,long a,int l,int d){int f;f=open(n,577,420);if(f<0)return -1;write(f,a,l);close(f);return 0;}
#endif
cp(long a,long b,int n){H n--)I b)W(a++,K(b++));J W(a++,0);}r(c){I g);J{g=c;z[9]=l;}t=0;}s(){H C*(C-10))P++;}e(b){I 10223-ep Q E 6);J W(O+ep++,b);}w(v){e(v);e(v>>8);}rn(){H!(C-32)*(C-9))P++;a=0;c=NB;H 1){b=C;I((b|32)-96)*((b|32)-123)>>15);J I(b-47)*(b-58)>>15);J I b-95)break;I a-11 Q{W(c,b);c++;}a++;P++;}I 11-a Q a=11;H a-12 Q{W(c,0);c++;a++;}}fd(long t,int n,int y,int m){long p;long q;long u;q=NB;I m-3);J q=SB;a=0;H(1-m Q|(a-n Q){p=t;u=q;H K(p)==K(u)){I!K(u))return a;p++;u++;}I 1-m Q{I K(p)-33 Q I!K(u))return a;H K(t)*(K(t)-32))t++;I K(t))t++;J return 99;a++;}J{t+=y;a++;}}I m-1 Q return 99;cp(t,0,y);cp(t,NB,12);return a;}lx(){H 1){H!C*(0-x Q){x--;P=z[20+x];}A=C;I!A){t=0;R}I!(A-10)){P++;l++;z[4]=1;}J I A-33 Q P++;J I!((A-47)|(K(P+1)-42))){P+=2;H C*((C-42)|(K(P+1)-47))){I C-10);J{l++;z[4]=1;}P++;}I C)P+=2;}J I!((A-47)|(K(P+1)-47)))s();J I!((A-35)|!z[4]|x)){P++;rn();d=fd("define undef ifdef ifndef else endif",0,0,2);I!((d-2)*(d-3))){rn();c=((fd(Y,mc,44,0)-90 Q|!fd("__SCC__",0,0,2))^(d-2);I 7-cd Q E 11);J{b=Y+768+cd*2;wr(b,on);wr(b+20,on&&c);cd++;on=on&&c;}}J I!(d-4)){I!cd)E 11);J{b=Y+766+cd*2;on=rd(b)&&!rd(b+20);wr(b+20,1);}}J I!(d-5)){I!cd)E 11);J{cd--;on=rd(Y+768+cd*2);}}J I!on)d=9;J I!d){rn();I C-40);J E 11);a=fd(Y,mc,44,1);I a-mc);J{mc++;I 16-mc Q E 11);}H!(C-32)*(C-9))P++;c=0;b=Y+a*44+12;H C*(C-10)){I c-31 Q{W(b,C);b++;}c++;P++;}I 31-c Q E 11);H c*(K(b-1)-33 Q){b--;c--;}W(b,0);}J I!(d-1)){rn();a=fd(Y,mc,44,0);I a-90 Q W(Y+a*44,0);}J E 11);s();}J I!on)s();J break;}z[4]=0;A=C;I(((A|32)-96)*((A|32)-123)>>15)|!(A-95)){rn();a=fd("int if else while do for break continue return __SCC__",0,0,2);I a-10 Q{t=96+a;I a-9);J{t=2;y=1;}R}a=fd(Y,mc,44,0);I a-90 Q{I 7-x Q E 11);J{z[20+x]=P;x++;P=Y+a*44+12;L R}}a=fd(Y+1024,nn,12,1);I a-nn);J{nn++;I 112-nn Q E 6);}t=1;y=a;R}I(A-47)*(A-58)>>15){y=0;d=10;I A-48);J{d=8;P++;I(C|32)-120);J{d=16;P++;}}H 1){c=C;I(c-47)*(c-58)>>15)c-=48;J I((c|32)-96)*((c|32)-103)>>15)c=(c|32)-87;J c=99;I d-1-c Q break;y=y*d+c;P++;}H!((C|32)-108)*((C|32)-117))P++;t=2;R}I(A-34)*(A-39)){}J{b=A;P++;a=0;H C-b){I(!C)|!(C-10)){E 5);R}I!(C-92)){P++;A=C;P++;I!(A-110))c=10;J I!(A-116))c=9;J I!(A-114))c=13;J I!(A-48))c=0;J I!(A-120)){c=0;d=0;H d-2 Q{A=C;I(A-47)*(A-58)>>15)A-=48;J I((A|32)-96)*((A|32)-103)>>15)A=(A|32)-87;J A=99;I 15-A Q break;c=c*16+A;P++;d++;}}J c=A;}J{c=C;P++;}I 62-a Q{E 5);R}W(SB+a,c);a++;}P++;W(SB+a,0);y=a;t=3;I b-39);J{I a-1)E 5);y=K(SB);t=2;}R}P++;W(SB,A);W(SB+1,C);W(SB+2,0);a=fd("== != <= >= && || << >> ++ -- += -=",0,0,3);t=A;I a-90 Q{t=16+a;P++;}R}main(){
#ifdef __SCC__
S=0xb600;O=0x8000;Y=0x7600;
#else
S=mmap(0,10240,3,98,-1,0);O=mmap(0,13824,3,98,-1,0);Y=mmap(0,4096,3,98,-1,0);
#endif
cp(Y,0,2560);puts("SCCSELF1");printf("SRC: ");gets(NB);printf("OUT: ");gets(GB);I!K(NB)|!K(GB))return 1;b=fread(NB,S,10239);I b>>15){puts("ERR FILE");return 1;}W(S+b,0);W(S+b+1,0);P=S;l=1;on=1;z[4]=1;ep=16;cp(O,0,16);L H t*!g){I l-z[8]){e(31);w(l);z[8]=l;}I!(t-1)){e(1);e(y);}J I!(t-2)){e(2);w(y);}J I!(t-3)){e(3);e(y);I 10223-ep-y Q E 6);cp(O+ep,SB,y);ep+=y;}J e(t);L}I g){printf("ERR LINE %d E%d\n",z[9],g);return 1;}e(0);c=ep;cp(O+ep,Y+1024,nn*12);ep+=nn*12;I 10224-ep Q{printf("ERR LINE %d E6\n",l);return 1;}cp(O,"TK\x01",3);wr(O+4,c);W(O+8,nn);I fsave(GB,O,ep,16384)>>15){puts("ERR FILE");return 1;}printf("OK %d\n",ep);return 0;}
