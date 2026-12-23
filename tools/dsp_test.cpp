#include "../GluedDsp.h"
#include <cstdio>
#include <random>
#include <chrono>
#include <complex>
#include <initializer_list>
using namespace glued; int bad=0; const double F=192000;
void ck(bool o,const char*s){if(!o){bad++;printf("   ^^ ECHEC %s\n",s);}}
double dB(double x){return 20*log10(std::max(std::abs(x),1e-15));}
Engine mk(Params p,double fs=F){Engine e;e.p=p;e.prepare(fs);return e;}
double tone(const std::vector<double>&v,double f,double fs){std::complex<double>s=0;double w=0;size_t N=v.size();for(size_t i=0;i<N;i++){double h=.5-.5*cos(2*kPi*i/N);s+=h*v[i]*std::polar(1.,-2*kPi*f*i/fs);w+=h;}return 2*std::abs(s)/w;}
double sq(Engine&e,double lin,double sec){double l=0,r;for(long i=0;i<(long)(e.fs*sec);i++){l=r=((long)(i*2000/e.fs)%2?1:-1)*lin;e.process(l,r,0,0);}return e.cell[0].c1+e.cell[0].c2;}
int main(){
 puts("1. RATIO : reduction par tranche de 10 dB au-dessus du seuil (attendu 5 / 7,5 / 9)");
 for(double R:{2.,4.,10.}){Params p;p.ratio=R;p.attackMs=1;p.releaseS=1.2;p.thresholdDb=-40;auto a=mk(p),b=mk(p);double g=sq(b,1,1)-sq(a,dbToLin(-10),1);printf("   %4.0f:1 -> %.2f dB\n",R,g);ck(std::abs(g-10*(1-1/R))<.25,"ratio");}
 puts("   coude : etendue entre 10 % et 90 % de la pente finale");double pk=99;
 for(double R:{2.,4.,10.}){Params p;p.ratio=R;p.attackMs=.1;p.releaseS=1e6;auto e=mk(p);double f=1-1/R,a=99,b=99,pv=0;for(double in=-30;in<60;in+=.1){Cell c;double g=0;for(int i=0;i<20000;i++)g=c.step(in,0,1000,e.n);double q=(g-pv)/.1/f;if(in>-30){if(a>98&&q>.1)a=in;if(b>98&&q>.9)b=in;}pv=g;}printf("   %4.0f:1 -> %.1f dB\n",R,b-a);ck(b-a<pk&&b>a,"coude");pk=b-a;}
 puts("2. ATTACK (4:1, 20 dB au-dessus) : temps a 63 %");
 for(double a:{.01,.1,.3,1.,3.,10.,30.}){Params p;p.attackMs=a;p.releaseS=1.2;auto e=mk(p);auto z=mk(p);double fin=sq(z,1,1);int i=0;for(;e.cell[0].c1<.632*fin&&i<F;i++){double l=1,r=1;l=r=(i/96%2?1:-1);e.process(l,r,0,0);}double t=(i)/F*1000;static double prev=-1;printf("   %5.2f -> %.3f ms (constante interne %.3f, charge acceleree : temps recale sur The Glue avec Klone)\n",a,t,attackRaw(a));ck(t>prev&&t<attackRaw(a)*1.1+.02,"attaque croissante");prev=t;}
 puts("3. RELEASE : retour a 37 % de la constante interne");
 for(double q:{.1,.2,.4,.6,.8,1.2}){Params p;p.attackMs=1;p.releaseS=q;auto e=mk(p);double g=sq(e,1,1);long i=0;for(;e.cell[0].c1>g*.3679;i++){double l=0,r=0;e.process(l,r,0,0);}printf("   %.1f -> %.3f s (constante interne %.3f, recalee sur The Glue)\n",q,i/F,releaseRaw(q));ck(std::abs(i/F-releaseRaw(q))<.01*releaseRaw(q)+.001,"release");}
 puts("4. AUTO : part lente (socle) et reduction restante 0,4 s apres la fin");
 double pv=-1;for(double d:{.02,.2,1.,5.,15.}){Params p;p.attackMs=1;p.releaseS=0;auto e=mk(p);double g=sq(e,1,d),s=e.cell[0].c2;for(int i=0;i<F*.4;i++){double l=0,r=0;e.process(l,r,0,0);}double rest=e.cell[0].c1+e.cell[0].c2;printf("   %5.2f s fort : total %.1f dB, socle %.1f dB, reste %.1f dB\n",d,g,s,rest);ck(rest>pv,"auto");pv=rest;}
 puts("5. RANGE (10:1, 40 dB au-dessus) : reduction finale / reduction 0,3 ms apres l'attaque");
 for(double R:{0.,6.,15.,40.,60.,82.}){Params p;p.ratio=10;p.thresholdDb=-40;p.rangeDb=R;p.attackMs=1;p.releaseS=1.2;auto a=mk(p),b=mk(p);double fin=sq(a,1,1),t=sq(b,1,.0003);printf("   %2.0f dB -> %.2f / %.2f dB\n",R,fin,t);ck(fin<=std::max(R,.01)+.01,"range");}
 puts("6. PEAK CLIP");printf("   -2 dB -> %.3f | -1 -> %.3f | 0 -> %.3f | +1 -> %.3f | +20 -> %.3f dB\n",dB(peakClip(dbToLin(-2))),dB(peakClip(dbToLin(-1))),dB(peakClip(1)),dB(peakClip(dbToLin(1))),dB(peakClip(10)));ck(std::abs(dB(peakClip(10))+.5)<1e-9,"plafond");
 puts("7. COUPE-BAS 200 Hz vu par le detecteur");
 for(double f:{50.,100.,200.,2000.}){Params p;p.hpHz=200;p.dcBlock=true;auto e=mk(p);double m=0;for(int i=0;i<F;i++){double x=sin(2*kPi*f*i/F),l=x,r=x;double b=e.hx[0];(void)b;e.process(l,r,0,0);double g=tan(kPi*200/F),lp=(e.hx[0]);(void)lp;(void)g;if(i>F/2){double a=g/(1+g);double v=(e.hx[0]-b)/2;m=std::max(m,std::abs(e.dy[0]-(b+v)));(void)a;}}double th=dB(f/hypot(f,200.));printf("   %4.0f Hz : %.2f dB (theorie %.2f)\n",f,dB(m),th);ck(std::abs(dB(m)-th)<.05,"coupe-bas");}
 puts("8. Neutralite (ecart avec un simple anti-continu)");
 for(int q=0;q<2;q++){Params p;p.makeupDb=12;p.thresholdDb=-40;if(q)p.in=false;else p.mix=0;auto e=mk(p);Params z;z.thresholdDb=60;auto ref=mk(z);std::mt19937 g(1);std::normal_distribution<double>n(0,.2);double m=0;for(int i=0;i<F;i++){double l=n(g),r=n(g),a=l,b=r;e.process(l,r,0,0);ref.process(a,b,0,0);m=std::max(m,std::abs(l-a));}printf("   %s : %.0f dB\n",q?"COMP coupe":"MIX 0 %",dB(m));ck(dB(m)<-120,"neutre");}
 puts("9. SURECHANTILLONNAGE a 48 kHz");
 for(int M:{1,2,4,8,16}){Params z;z.thresholdDb=60;Processor q;q.eng.p=z;q.prepare(48000,M);double w=0,w2=0;for(double f:{100.,1000.,10000.,20000.}){std::vector<double>v;for(int i=0;i<24000;i++){double l=.5*sin(2*kPi*f*i/48000),r=l;q.sample(l,r);if(i>=14400)v.push_back(l);}double e=std::abs(dB(tone(v,f,48000)/.5));(f<15000?w:w2)=std::max(f<15000?w:w2,e);}
  Processor k;k.eng.p=z;k.prepare(48000,M);int at=0;double mx=0;for(int i=0;i<400;i++){double l=i==0,r=l;k.sample(l,r);if(std::abs(l)>mx){mx=std::abs(l);at=i;}}
  Params c;c.clip=true;c.thresholdDb=60;c.ratio=2;Processor h;h.eng.p=c;h.prepare(48000,M);h.eng.mk.snap(0);std::vector<double>v;double f=5000+1./3;for(int i=0;i<72000;i++){double l=2*sin(2*kPi*f*i/48000),r=l;h.sample(l,r);if(i>=24000)v.push_back(l);}
  double al=0;for(double b=100;b<20000;b+=50){double hh=std::round(b/f)*f;if(std::abs(b-hh)<60)continue;for(int o=3;o<60;o+=2){}al=std::max(al,tone(v,b,48000));}
  // repliements exacts des harmoniques impaires
  for(int o=5;o<80;o+=2){double b=std::fmod(o*f,48000);if(b>24000)b=48000-b;if(b<20000&&std::abs(std::remainder(b,f))>20)al=std::max(al,tone(v,b,48000));}
  Params e;e.thresholdDb=-20;Processor cpu;cpu.eng.p=e;cpu.prepare(48000,M);std::mt19937 g(1);std::normal_distribution<double>n(0,.3);std::vector<double>ns(480000);for(auto&x:ns)x=n(g);auto t0=std::chrono::steady_clock::now();double s=0;for(double x:ns){double l=x,r=-x;cpu.sample(l,r);s+=l;}double cp=std::chrono::duration<double>(std::chrono::steady_clock::now()-t0).count()*10;
  printf("   x%-2d latence %3d (mesuree %3d) | ecart <=10k %.3f dB, 20k %.3f dB | repliement du clip %6.1f dB | CPU %.1f %%%s\n",M,q.latency,at,w,w2,dB(al/v.size()*v.size()),cp,s==1.234?"!":"");ck(at==q.latency,"latence");ck(w<.01&&w2<.1,"bande passante");}
 puts("10. Distorsion d'un grave de 50 Hz (10 dB de reduction env.)");
 for(auto a:{std::pair<double,double>{.1,.1},{10,.4},{30,1.2}}){Params p;p.attackMs=a.first;p.releaseS=a.second;auto e=mk(p,48000);std::vector<double>v;for(int i=0;i<48000*5;i++){double l=.6*sin(2*kPi*50*i/48000),r=l;e.process(l,r,0,0);if(i>=48000*4)v.push_back(l);}double h=0;for(int o=2;o<20;o++)h+=pow(tone(v,50*o,48000),2);printf("   attaque %.1f ms / release %.1f s : %.3f %%\n",a.first,a.second,100*sqrt(h)/tone(v,50,48000));}
 puts("11. Meme comportement a toute frequence : reduction moyenne sur un signal rythme");
 double rf=0;for(double fs:{44100.,48000.,96000.,192000.}){Params p;p.thresholdDb=-30;p.attackMs=3;p.releaseS=.1;Processor q;q.eng.p=p;q.prepare(fs,4);double s=0;long N=(long)(fs*4);for(long i=0;i<N;i++){double t=i/fs,b=fmod(t,.5),l=.8*exp(-b*12)*sin(2*kPi*80*t),r=l;q.sample(l,r);s+=q.eng.cell[0].c1;}s/=N;if(!rf)rf=s;printf("   %6.0f Hz : %.3f dB\n",fs,s);ck(std::abs(s-rf)<.05,"frequence");}
 {std::mt19937 g(3);std::normal_distribution<double>n(0,1);double mx=0;long c=0;for(double a:{.01,.1,30.})for(double R:{2.,4.,10.})for(double q:{0.,.1,1.2})for(double rg:{0.,15.,82.}){Params p;p.attackMs=a;p.ratio=R;p.releaseS=q;p.rangeDb=rg;p.thresholdDb=-40;p.makeupDb=40;p.clip=true;p.hpHz=90;p.link=.5;auto e=mk(p);for(int i=0;i<30000;i++){double l=n(g)*(i%5000<50?100:1),r=n(g)*(i%7000<2000?0:1);e.process(l,r,0,0);if(!std::isfinite(l+r))bad++;mx=std::max({mx,std::abs(l),std::abs(r)});}c++;}printf("12. Signal extreme, %ld combinaisons : crete %.3f dB, aucune valeur invalide\n",c,dB(mx));ck(dB(mx)<-.499,"stabilite");}
 {Params p;p.thresholdDb=60;auto e=mk(p,48000);double pr=0,m=0;for(int i=0;i<9600;i++){if(i==4800){p.makeupDb=12;e.set(p);}double l=.1,r=.1;e.dcA=1;e.process(l,r,0,0);if(i>10)m=std::max(m,std::abs(l-pr));pr=l;}printf("13. Saut de MAKEUP 0 -> 12 dB : plus grand pas %.5f pour une course de 0,298\n",m);ck(m<.003,"zip");}
 {double w=0;for(double R:{2.,4.,10.})for(double in:{-10.,-3.,0.,5.,20.,40.}){Params p;p.ratio=R;p.attackMs=.1;p.releaseS=1e6;auto e=mk(p);Cell c;double g=0,a=1e9,b=0;for(int i=0;i<60000;i++){g=c.step(in,0,82,e.n);if(i>50000){a=std::min(a,g);b=std::max(b,g);}}double lo=0,hi=82,d;for(int i=0;i<80;i++){double m=(lo+hi)/2,u=(in-m)/e.n.knee;const double sp=kKneeQuad?(u<=-.5?0:(u>=.5?u:.5*(u+.5)*(u+.5))):std::log1p(exp(u));(Cell::ceiling(e.n.k*e.n.knee*sp,82,d)>m?lo:hi)=m;}w=std::max({w,b-a,std::abs(g-lo)});}printf("13b. Equilibre : ecart max avec la solution exacte et ondulation propre %.1e dB\n",w);ck(w<1e-4,"equilibre");}
 puts("14. PEAK CLIP pousse (+12 dB), crete reelle en sortie apres retour a 48 kHz");
 for(int M:{1,4,8}){Params p;p.thresholdDb=60;p.clip=true;Processor q;q.eng.p=p;q.prepare(48000,M);std::mt19937 g(5);std::normal_distribution<double>n(0,1);double m=0,z=0;for(int i=0;i<480000;i++){z+=.3*(n(g)-z);double l=2.5*z,r=l;q.sample(l,r);m=std::max(m,std::abs(l));}printf("   x%d : %.2f dBFS\n",M,dB(m));}
 printf("\nECHECS : %d\n",bad);return bad;}
