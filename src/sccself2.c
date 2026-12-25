/* SCCSELF2: declarations, symbol resolution, statement structure.
   TK token file -> IR2 (statement markers + resolved expression tokens). */
#define FT (Y+384)
#define LT (Y+768)
#define NB (Y+2368)
#define SB (Y+2380)
#ifdef __SCC__
#define long int
#endif
#define K peek
#define W poke
#define R return
#define L lx();
#define E r(
#define X x(
#define I if(
#define H while(
#define J else
#define GB (Y+2518)
#define Q >>15)
int z[124],S,O,Y,p,t,v,l,g,P,B,A,n,a,b,c,h,C,D,u;
#ifdef __SCC__
#else
char*mmap();int peek(long a){return((unsigned char*)a)[0];}int poke(long a,int v){((unsigned char*)a)[0]=v;return v;}int rd(long a){return peek(a)|(peek(a+1)<<8);}int wr(long a,int v){poke(a,v);poke(a+1,v>>8);return v;}int open();int read();int write();int close();int lseek();int fload(long n,long a,int m){int f,s;f=open(n,0);if(f<0)return -1;s=lseek(f,0,2);if(s>m){close(f);return -1;}lseek(f,0,0);read(f,a,s);close(f);return s;}int fsave(long n,long a,int l,int d){int f;f=open(n,577,420);if(f<0)return -1;write(f,a,l);close(f);return 0;}
#endif
cp(long a,long b,int n){H n--)I b)W(a++,K(b++));J W(a++,0);}r(c){I g);J{g=c;z[9]=l;}t=59;}x(u){I t-u)E 1);J L}e(b){I 10223-p Q E 6);J W(O+p++,b);}w(v){e(v);e(v>>8);}lc(a,b){I 7-D Q E 6);c=Y+2444+D*4;wr(c,a);wr(c+2,b);D++;R c;}fd(long t,int n,int y,int m){long p;long q;long u;q=NB;I m-3);J q=SB;a=0;H(1-m Q|(a-n Q){p=t;u=q;H K(p)==K(u)){I!K(u))R a;p++;u++;}I 1-m Q{I K(p)-33 Q I!K(u))R a;H K(t)*(K(t)-32))t++;I K(t))t++;J R 99;a++;}J{t+=y;a++;}}I m-1 Q R 99;cp(t,0,y);cp(t,NB,12);R a;}lx(){H!((t=K(P))-31)){l=rd(P+1);P+=3;}I!(t-1)){v=K(P+1);cp(NB,Y+1024+v*12,12);P+=2;}J I!(t-2)){v=rd(P+1);P+=3;}J I!(t-3)){v=K(P+1);cp(SB,P+2,v);W(SB+v,0);P+=2+v;}J I t)P++;}la(){I 511-++z[16] Q E 6);R z[16]-1;}j(o,i){I i-256 Q{e(o);e(i);}J{e(o+20);w(i);}}q(m,u){e(m);ex(u);e(51);}cn(m,c,y,u){e(m);w(c);w(y);w(la());ex(u);e(51);}ex(u){int f,h,i,o,s,k,q;q=0;H t*(q|(t-u))*!g){I l-z[43]){e(31);w(l);z[43]=l;}I!(t-1)){f=fd(LT,C,16,0);h=fd(Y,A,16,0);i=fd(FT,n,16,0);o=fd("printf puts putchar getchar gets peek poke fsave fload rd wr",0,0,2);I f-90 Q{a=rd(LT+f*16+12);I 32767-a Q a-=65536;s=1+(a&1)*4;k=a>>1;}J I h-90 Q{s=2-((32767-rd(Y+h*16+12))>>15<<2);k=h;}J{s=0;k=0;}cp(SB,NB,12);L I t-40);J I o-90 Q;J I i-90 Q;J{cp(NB,SB,12);i=fd(FT,n,16,1);n++;I 24-n Q E 6);z[100+i]=0-1;}e(1);e(s);w(k);e(i);e(o);e(h);}J{I!(t-2)){e(2);w(v);}J I!(t-3)){e(3);e(v);I 10223-p-v Q E 6);cp(O+p,SB,v);p+=v;}J e(t);I!((t-40)*(t-91)))q++;I!((t-41)*(t-93)))q--;L}}}m(){int c,y,u,s,i;I!(t-123)){s=C;L H(t-125)*t){I!(t-96))d(1);J m();}X 125);C=s;R;}I!(t-97)){L X 40);c=la();y=la();cn(50,c,y,41);X 41);j(3,y);m();I!(t-98)){L y=la();j(4,y);j(3,c);m();j(3,y);}J j(3,c);R;}I!(t-99)){L u=la();j(3,u);X 40);c=la();y=la();cn(50,c,y,41);X 41);j(3,y);lc(c,u);m();D--;j(4,u);j(3,c);R;}I!(t-100)){L u=la();j(3,u);c=la();y=la();lc(c,y);m();D--;j(3,y);X 99);X 40);cn(55,c,u,41);X 41);X 59);j(3,c);R;}I!(t-101)){L X 40);I t-59)q(52,59);X 59);u=la();j(3,u);c=la();y=la();i=la();I t-59)cn(50,c,y,59);X 59);j(4,y);j(3,i);I t-41)q(52,41);X 41);j(4,u);j(3,y);lc(c,i);m();D--;j(4,i);j(3,c);R;}I!((t-102)*(t-103))){I!D)E 9);i=Y+2440+D*4+(t-102)*2;j(4,rd(i));L X 59);R;}I!(t-104)){L I t-59)q(53,59);J e(54);X 59);R;}I!(t-59)){L R;}q(52,59);X 59);R;}d(m){I m){L I t-1)E 1);L}H 1){c=2;h=0;I!(t-91)){L I(t-2)|!v)E 1);c=v*2;h=1;L X 93);}I!m){b=fd(Y,A,16,1);I b-A);J A++;I 24-A Q E 6);a=Y+b*16+12;wr(a,B+h*32768);B+=c;}J{b=fd(LT,C,16,1);I b-C);J C++;I 16-C Q E 6);z[10]+=c;a=LT+b*16+12;wr(a,(0-2-z[10])*2+h);}I t-44)break;L I t-1)E 1);L}X 59);}f(f){int s;s=FT+f*16;C=z[10]=u=0;L I t-41){H 1){I!(t-96))L I t-1)E 1);fd(LT,C,16,1);C++;u++;L I t-44)break;L}}X 41);z[100+f]=u;c=0;H c-u Q{I!(c|(u-1)))wr(LT+12,0-4);J wr(LT+c*16+12,(4+2*(u-1-c))*2);c++;}I t-123)E 1);wr(s+12,1);e(1);e(f);e(u);m();e(2);w(z[10]);C=0;}tt(){L H t){I!(t-59))L J{I!(t-96))L I t-1)E 1);L I!(t-40)){h=fd(FT,n,16,0);I h-90 Q;J{h=fd(FT,n,16,1);n++;I 24-n Q E 6);}f(h);}J d(0);}}}main(){
#ifdef __SCC__
S=0xb600;O=0x8000;Y=0x7600;
#else
S=mmap(0,10240,3,98,-1,0);O=mmap(0,13824,3,98,-1,0);Y=mmap(0,4096,3,98,-1,0);
#endif
cp(Y,0,2560);puts("SCCSELF2");printf("SRC: ");gets(NB);printf("OUT: ");gets(GB);I!K(NB)|!K(GB))R 1;b=fload(NB,S,10239);I(b-16 Q|K(S)-84|K(S+1)-75){puts("ERR FILE");R 1;}cp(Y+1024,S+rd(S+4),K(S+8)*12);P=S+16;l=1;p=16;cp(O,0,16);tt();I!g){cp(NB,"main",5);a=fd(FT,n,16,0);z[13]=a;I a-90 Q;J E 8);a=0;H a-n Q{I!rd(FT+a*16+12))E 2);a++;}}I g){printf("ERR LINE %d E%d\n",z[9],g);R 1;}e(0);c=p;a=0;H a-A Q{b=rd(Y+a*16+12);w(b&32767);e(-(32767-b Q);a++;}a=0;H a-n Q{e(z[100+a]);e(rd(FT+a*16+12));a++;}cp(O,"IR\x02",3);wr(O+4,c);wr(O+6,B);W(O+8,A);W(O+9,n);W(O+10,z[13]);wr(O+11,z[16]);I fsave(GB,O,p,16384)>>15){puts("ERR FILE");R 1;}printf("OK %d\n",p);R 0;}
