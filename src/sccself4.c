/* SCCSELF4: machine code generation. IR3 -> OB object file.
   User code is placed at its final offset (970); labels are resolved
   here, globals/functions/strings in SCCSELF5 via the OB trailer. */
#define GT Y
#define FT (Y+96)
#define LT (Y+192)
#ifdef __SCC__
#define long int
#endif
#define K peek
#define W poke
#define R return
#define I if(
#define H while(
#define J else
#define T t==
#define NB (Y+2304)
#define GB (Y+2432)
#define Q >>15)
#define F jp(4,
int z[124],S,O,Y,p,t,v,g,P,G,C,n,x,a,b,c,d,A,u,N;
#ifdef __SCC__
#else
char*mmap();int peek(long a){return((unsigned char*)a)[0];}int poke(long a,int v){((unsigned char*)a)[0]=v;return v;}int rd(long a){return peek(a)|(peek(a+1)<<8);}int wr(long a,int v){poke(a,v);poke(a+1,v>>8);return v;}int open();int read();int write();int close();int lseek();int fload(long n,long a,int m){int f,s;f=open(n,0);if(f<0)return -1;s=lseek(f,0,2);if(s>m){close(f);return -1;}lseek(f,0,0);read(f,a,s);close(f);return s;}int fsave(long n,long a,int l,int d){int f;f=open(n,577,420);if(f<0)return -1;write(f,a,l);close(f);return 0;}
#endif
es(long s,int n){H n--)e(K(s++));}cp(long a,long b,int n){H n--)I b)W(a++,K(b++));J W(a++,0);}r(c){I g);J g=c;t=0;}e(b){I 12287-p Q r(6);J W(O+p++,b);}w(v,r){I r)bm(p);pp(v,v>>8);}jp(k,c,t){I!(k-3)){H c){a=rd(O+c);wr(O+c,32768+t);bm(c);c=a;}R;}I!(k-4)){e(205);I c-15 Q a=K("\x00\x16\x19\x6f\x78\x84\x8b\x92\x99\xa0\xa7\xaa\xad\xb4\xc3"+c);J a=K("\xca\xd0\xd5\xdb\xe4\xe9\xf1\xa4\xbc\xca\x0a\x21\x73\x09\x14\x14\x26\x38\x4e\x47"+c-15);w(32880+a-((21-c)>>15<<8)-((24-c)>>15<<8)-((27-c)>>15<<8),1);R;}I!(k-1))es("\x7c\xb5\xca",3);J I!(k-2))es("\x7c\xb5\xc2",3);J e(195);a=p;w(c,0);R a;}bm(i){i++;W(O+12288+(i>>3),K(O+12288+(i>>3))|(128>>(i&7)));}pz(n){I 255-N Q r(6);b=N;N++;wr(Y+1280+b*4,p);W(Y+1282+b*4,n>>8);W(Y+1283+b*4,n);w(0,0);}gw(i){w(rd(i),0);wr(i,p-2);}h(i){I!(i-11))e(25);J I!(i-12))es("\xb7\xedR",3);J I i-8 Q F K("\x06\x07\x05\x08\x09\x0c\x0a\x0b"+i),0);J F K("\x0d\x03\x04\x00\x00\x00\x01\x02"+i-8),0);}q(){A=K(P++);R A;}qv(a){I t-20 Q{A=q();I a*(127-A Q)A-=256;R A;}R qw();}qw(){A=rd(P);P+=2;I 32767-A Q A-=65536;R A;}pp(a,b){e(a);e(b);}ld(k,d){I!(k-7)){e(42);pz(d);}J I!((k-1)*(k-5))){pp(62,d);F 19-!(k-5),0);}J I!(k-2)){e(42);gw(Y+d*4+2);}J I!(k-6)){e(33);gw(Y+d*4+2);}J I!(k-3))F 16,0);}st(k,d){I!(k-7)){e(34);pz(d);}J I!(k-1)){pp(62,d);F 20,0);}J I!(k-2)){e(34);gw(Y+d*4+2);}J{e(209);F 17,0);}}id4(o,p,k,d){I!(k-3)){pp(62,!(o-24));F 29,0);I p)e(35+!(o-25)*8);}J{ld(k,d);I p)e(229);e(35+!(o-25)*8);st(k,d);I p)e(225);}}cm(o,t){I o){es("\x7c\xb5",2);z[30]=194+!(o-1)*8;}J z[30]=195;a=rd(LT+t*2);I 16383-a Q{e(z[30]);w(32768+a-16384,1);}J{e(z[30]);b=p;w(a,0);wr(LT+t*2,b);}}m(){H 1){t=q();I!t)R;I T 1){v=q();c=q();d=FT+v*4;jp(3,rd(d+2),p);wr(d+2,0);wr(d,p);z[17]=c;u=0;e(17);z[16]=p;w(0,0);F 31,0);}J I T 2){x=qw();e(33);w(0,0);jp(3,u,p);e(62);c=z[17];e(c);F 32,0);wr(O+z[16],-x);}J I T 3|T 23){v=qv(0);I 543-v Q r(6);a=rd(LT+v*2);I a-16384 Q jp(3,a,p);wr(LT+v*2,p+16384);}J I!((t-4)*(t-5)*(t-6)*(t-24)*(t-25)*(t-26))){x=t-4+((20-t)>>15&-20);v=qv(0);I 543-v Q r(6);cm(x,v);}J I T 7)u=jp(0,u,0);J I T 8|T 22){x=qv(0);e(33);w(x,0);}J I T 9){c=q();v=p+6;e(33);w(32768+v,1);e(195);w(32768+v+c+1,1);I 12287-p-c Q r(6);cp(O+p,P,c);p+=c;e(0);P+=c;}J I T 12)e(229);J I T 13){pp(41,209);e(25);}J I T 14){v=q();I(v-5 Q|!(v-11)|!(v-13))e(209);J pp(235,225);h(v);}J I T 32){v=qv(0);x=qw();a=rd(LT+v*2);d=LT+x*2;I 16383-rd(d) Q jp(3,a,rd(d)-16384);J I a*(a-16384 Q){H rd(O+a))a=rd(O+a);I rd(d)-16384 Q wr(O+a,rd(d));J wr(O+a,0);wr(d,rd(LT+v*2));}}J I T 49){v=q();I!(v-2))es("\xc1\xe1\xc5\xe5",4);J I!(v-3))es("\xc1\xd1\xe1\xc5\xd5\xe5",6);J I!(v-4))es("\xc1\xd1\xe1\xf1\xc5\xd5\xe5\xf5",8);J{e(62);e(v);es("\x47\xcb\x38\x21\x00\x00\x39\x5f\x16\x00\x1b\xeb\x29\x19\x1a\x4f\x7e\x12\x79\x77\x23\x13\x1a\x4f\x7e\x12\x79\x77\x2b\x2b\x2b\x13\x10\xec",34);}}J I T 40)F q(),0);J I T 41){e(62);e(q());}J I T 42|T 46|T 47){e(K("\x2a\x00\x00\x00\x21\x22"+t-42));gw(Y+q()*4+2);}J I T 43){a=q();x=qw();e(a);pz(x);}J I T 44){a=q();H a--)e(193);}J I T 45){e(205);gw(FT+q()*4+2);}J I T 48)e(209);J I T 51)e(q());J I T 52){e(253);a=q();e(a);e(q());}J I T 53)e(225);J I T 54){v=q();ld(v,qw());}J I T 55){v=q();st(v,qw());}J I T 56){v=q();a=q();x=q();id4(v,a,x,qw());}J r(1);}}main(){
#ifdef __SCC__
S=0xb600;O=0x8000;Y=0x7600;
#else
S=mmap(0,10240,3,98,-1,0);O=mmap(0,13824,3,98,-1,0);Y=mmap(0,4096,3,98,-1,0);
#endif
cp(Y,0,2560);puts("SCCSELF4");printf("SRC: ");gets(NB);printf("OUT: ");gets(GB);I!K(NB)|!K(GB))R 1;b=fload(NB,S,10239);I(b-16 Q|K(S)-73|K(S+1)-82|K(S+2)-3){puts("ERR FILE");R 1;}G=rd(S+6);C=K(S+8);n=K(S+9);z[13]=K(S+10);P=S+rd(S+4);t=0;H t-C Q{v=rd(P);wr(Y+t*4,v+K(P+2)*32768);P+=3;t++;}t=0;H t-n Q{v=K(P);I 127-v Q v-=256;z[100+t]=v;P+=2;t++;}cp(O,0,970);cp(O+12288,0,1536);p=970;P=S+16;u=N=0;m();I g){printf("ERR LINE %d E%d\n",z[9],g);R 1;}cp(O,"OB\x01",3);W(O+3,z[100+z[13]]);wr(O+4,p);wr(O+6,G);W(O+8,C);W(O+9,n);W(O+10,z[13]);a=(p+55)>>3;cp(O+p,O+12288+121,a-121);c=p+a-121;wr(O+c,N);cp(O+c+2,Y+1280,N*4);cp(O+c+2+N*4,Y,192);c+=194+N*4;I fsave(GB,O,c,16384)>>15){puts("ERR FILE");R 1;}printf("OK %d\n",c);R 0;}
