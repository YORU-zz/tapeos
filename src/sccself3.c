/* SCCSELF3: expression parsing and lowering to primitive IR3.
   IR2 -> IR3. Loads, stores, calls and ++/-- become primitives.
   Keep block nesting <= 8: SCC parse_block rejects blkdep >= 8 (E6). */
#define SB (Y+1740)
#define GB (Y+2502)
#ifdef __SCC__
#define long int
#endif
#define K peek
#define W poke
#define R return
#define L lx();
#define B b(0);
#define V v();
#define I if(
#define H while(
#define J else
#define U pp(
#define Q >>15)
#define F e(12);
#define G r(1);
int z[65],S,O,Y,p,t,y,l,g,P,s,k,M,Z,T,a,h,c,A,D;
#ifdef __SCC__
#else
char*mmap();int peek(long a){return((unsigned char*)a)[0];}int poke(long a,int v){((unsigned char*)a)[0]=v;return v;}int rd(long a){return peek(a)|(peek(a+1)<<8);}int wr(long a,int v){poke(a,v);poke(a+1,v>>8);return v;}int open();int read();int write();int close();int lseek();int fread(long n,long a,int m){int f,s;f=open(n,0);if(f<0)return -1;s=lseek(f,0,2);if(s>m){close(f);return -1;}lseek(f,0,0);read(f,a,s);close(f);return s;}int fsave(long n,long a,int l,int d){int f;f=open(n,577,420);if(f<0)return -1;write(f,a,l);close(f);return 0;}
#endif
cp(long a,long h,int n){H n--)I h)W(a++,K(h++));J W(a++,0);}r(c){I g);J{g=c;z[9]=l;}t=51;}x(u){I t-u)G J L}e(h){I 10223-p Q r(6);J W(O+p++,h);}w(v){U v,v>>8);}pp(a,h){e(a);e(h);}v(){I s){U 54,s);w(k);s=0;}}m(o,p){I(s-1)*(s-2)*(s-3)*(s-7))r(10);U 56,o);U p,s);w(k);I p|(s-1))s=0;}j(o,i){I i-256 Q U o,i);J{e(o+20);w(i);}}f(u,q,c,y,a){A=1;z[18]=c;M=y;D=0;z[20]=a;B A=0;I 0-D Q{e(32);w(D);w(c);}I s-8){I s-9){V j(u,q);}J I u-5)j(4,y);}J j(u,q);}sv(m){I m){s=z[60];k=z[61];}J{z[60]=s;z[61]=k;}cp(z+62-18*m,z+44+18*m,6);}eb(long s){H K(s))U 51,K(s++)-1);}sb(){int q;q=A;A=0;B A=q;V x(93);e(13);s=3;}lx(){H!((t=K(P))-31)){l=rd(P+1);P+=3;}I!(t-1)){s=K(P+1);k=rd(P+2);I 32767-k Q k-=65536;z[44]=K(P+4);z[45]=K(P+5);z[46]=K(P+6);P+=7;}J I!(t-2)){y=rd(P+1);P+=3;}J I!(t-3)){y=K(P+1);cp(SB,P+2,y);W(SB+y,0);P+=2+y;}J I t)P++;}q(){int o,f,n,i,u;I(t-45)*(t-43)*(t-33)*(t-126)){}J{o=t;u=A;A=0;L q();A=u;V I o-45){I o-33){I o-126);J U 40,34);}J U 40,15);}J U 40,14);R;}I(t-24)*(t-25)){}J{o=t;L q();m(o,0);R;}I!(t-40)){u=A;A=0;L B x(41);A=u;}J I!(t-2)){I y>>8){e(22);w(y);}J U 8,y);L s=0;}J I!(t-3)){U 9,y);I 10223-p-y Q r(6);cp(O+p,SB,y);p+=y;L s=0;}J I!(t-1)){f=s;a=k;i=z[44];o=z[45];n=z[46];L I!(t-40)){u=A;A=0;L I(o-5)*(o-6)*(o-9)*(o-10)){}J{B V I(o-6)*(o-10)){}J{x(44);F B V}I o-5){I o-6){I o-9){I o-10);J{U 48,40);e(17);}}J U 40,16);}J eb("\xd2\x7e\x13\x27\x01");}J eb("\x6f\x27\x01");x(41);A=u;s=0;R;}n=0;I t-41){B V n=1;I!(t-44)|o-90 Q{F H!(t-44)){L B V F n++;}}}x(41);A=u;I o-90 Q{I o);J U 41,n);e(40);e(K("\x15\x16\x17\x18\x19\x00\x00\x1a\x1b"+o));}J{U 45,i);n=0;}U 44,n);s=0;R;}s=f;k=a;I(t-91)|!s){I s);J r(2);}J{L sv(0);s=f;k=a;V F sv(1);sb();}}J G H!((t-91)*(t-24)*(t-25))){I t-91){m(t,1);L}J{V F L sb();}}}b(m){int o,y,i,n,d,c,g;I m-1 Q{b(1);I(t-61)*(t-26)*(t-27)){}J{I(s-1)*(s-2)*(s-3)*(s-7))r(10);n=s;d=k;o=t;L sv(0);s=n;k=d;I o-61){I n-3){V F}J{U 12,40);U 16,12);}}J I n-3);J F g=A;A=0;sv(1);B A=g;V I o-61)U 14,o-15);U 55,n);w(d);s=0;}R;}q();H 1){i=0;cp(SB,"3456677778899:::21\x7c\x5e\x26\x10\x11<>\x12\x13\x16\x17+-*/%\x14\x15",37);H K(SB+18+i)*(K(SB+18+i)-t))i++;I 17-i Q R;y=K(SB+i)-48;I y-m Q R;o=t;I(o-20)*(o-21)){V F L b(y+1);V U 14,i);s=0;}J{I A){I o-20){I 0-D Q{j(4,M);j(3,D);D=0-1;}J I s-9){I s-8){V j(6,M);}J j(6,M);}J j(4,M);L b(y+1);I s-9){I s-8)V s=8;}J s=9;}J{I!D)D=z[20];g=D;I g>>15)g=z[18];I s-9){V j(5,g);}L b(y+1);I s-9){V j(5,g);}s=9;}}J{V c=T++;I 511-T Q r(6);j(o-15,c);A=0;L b(y+1);V j(o-15,c);U 8,21-o);d=T++;I 511-T Q r(6);j(4,d);j(3,c);U 8,o-20);j(3,d);s=0;}}}}main(){
#ifdef __SCC__
S=0xb600;O=0x8000;Y=0x7600;
#else
S=mmap(0,10240,3,98,-1,0);O=mmap(0,13824,3,98,-1,0);Y=mmap(0,4096,3,98,-1,0);
#endif
puts("SCCSELF3");printf("SRC: ");gets(SB);printf("OUT: ");gets(GB);I!K(SB)|!K(GB))R 1;h=fread(SB,S,10239);I(h-16 Q|K(S)-73|K(S+1)-82|K(S+2)-2){puts("ERR FILE");R 1;}T=rd(S+11);z[51]=h;P=S+16;l=1;p=16;cp(O,0,16);H!g*(t=K(P++))){I!(t-31)){l=rd(P);P+=2;}J I!(t-1)){U 1,K(P));e(K(P+1));P+=2;}J I!(t-2)){e(2);w(rd(P));P+=2;}J I!((t-3)>>2)){j(t,K(P++));}J I!((t-23)>>2)){j(t-20,rd(P));P+=2;}J I!((t-50)*(t-55))){Z=t;a=rd(P);h=rd(P+2);c=rd(P+4);P+=6;L I Z-50)f(6,h,a,h,c);J f(5,a,a,h,c);I t-51)G }J I!((t-52)*(t-53))){Z=t;L B I Z-53);J{V e(7);}I t-51)G }J I!(t-54)){U 8,0);e(7);}J G }I g){printf("ERR LINE %d E%d\n",z[9],g);R 1;}e(0);wr(O+4,p);a=rd(S+4);cp(O+p,S+a,z[51]-a);p+=z[51]-a;cp(O,"IR\x03",3);wr(O+6,rd(S+6));W(O+8,K(S+8));W(O+9,K(S+9));W(O+10,K(S+10));I fsave(GB,O,p,16384)>>15){puts("ERR FILE");R 1;}printf("OK %d\n",p);R 0;}
