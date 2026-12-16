// ---- Orologio: stili, miniature e simulazione (64x32) ----
const CK_DAYN=[["DOM","LUN","MAR","MER","GIO","VEN","SAB"],["SUN","MON","TUE","WED","THU","FRI","SAT"],["DOM","LUN","MAR","MIE","JUE","VIE","SAB"],["DIM","LUN","MAR","MER","JEU","VEN","SAM"],["SON","MON","DIE","MIT","DON","FRE","SAM"]];
const CK_MONN=[["GEN","FEB","MAR","APR","MAG","GIU","LUG","AGO","SET","OTT","NOV","DIC"],["JAN","FEB","MAR","APR","MAY","JUN","JUL","AUG","SEP","OCT","NOV","DEC"],["ENE","FEB","MAR","ABR","MAY","JUN","JUL","AGO","SEP","OCT","NOV","DIC"],["JAN","FEV","MAR","AVR","MAI","JUN","JUL","AOU","SEP","OCT","NOV","DEC"],["JAN","FEB","MAR","APR","MAI","JUN","JUL","AUG","SEP","OKT","NOV","DEZ"]];
const CK_DEF=[[0xFFFFFF,0x32D0FF,0xFF5A5A],[0xFFFFFF,0x32D0FF,0xFF5A5A],[0xFF2A1E,0xFF8C28,0xFF2A1E],[0x5AE15A,0xFFAA00,0x8A8A99],[0xFFFFFF,0x32D0FF,0xFF3C3C],[0xFFFFFF,0x32D0FF,0xFF3C3C],[0xFFFFFF,0x32D0FF,0xFF3C3C],[0xFFFFFF,0x32D0FF,0xFF5A5A],[0x3CE6A0,0xFFC832,0xC850E6]];
const CK_CH="0123456789ABCDEFGHIJKLMNOPQRSTUVWXYZ-+%.,!?:'/";
const CK_GL=[0o75557,0o26227,0o71747,0o71717,0o55711,0o74717,0o74757,0o71111,0o75757,0o75717,0o25755,0o65656,0o34443,0o65556,0o74647,0o74644,0o34553,0o55755,0o72227,0o11152,0o55655,0o44447,0o57755,0o65555,0o25552,0o65644,0o25563,0o65655,0o34216,0o72222,0o55557,0o55552,0o55775,0o55255,0o55222,0o71247,0o700,0o2720,0o51245,0o2,0o24,0o22202,0o71202,0o2020,0o22000,0o11244];
const CK_SG=[[[0,0,1,0],[1,0,1,2],[1,2,0,2],[0,2,0,0]],[[.5,0,.5,2],[.5,0,0,.5]],[[0,0,1,0],[1,0,1,1],[1,1,0,1],[0,1,0,2],[0,2,1,2]],[[0,0,1,0],[1,0,1,2],[1,2,0,2],[.3,1,1,1]],[[0,0,0,1],[0,1,1,1],[1,0,1,2]],[[1,0,0,0],[0,0,0,1],[0,1,1,1],[1,1,1,2],[1,2,0,2]],[[1,0,0,0],[0,0,0,2],[0,2,1,2],[1,2,1,1],[1,1,0,1]],[[0,0,1,0],[1,0,.35,2]],[[0,0,1,0],[1,0,1,2],[1,2,0,2],[0,2,0,0],[0,1,1,1]],[[1,1,0,1],[0,1,0,0],[0,0,1,0],[1,0,1,2],[1,2,0,2]]];
const CK_M7=[0x3F,0x06,0x5B,0x4F,0x66,0x6D,0x7D,0x07,0x7F,0x6F];
const CK_PIECE=[0xFF2828,0xFF8C00,0xFFE600,0x28EB46,0x00E1FF,0x3264FF,0xC83CFF];
const CK_FT=[["XXX","X.X","X.X","X.X","X.X","X.X","XXX"],[".X.","XX.",".X.",".X.",".X.",".X.","XXX"],["XXX","..X","..X","XXX","X..","X..","XXX"],["XXX","..X","..X","XXX","..X","..X","XXX"],["X.X","X.X","X.X","XXX","..X","..X","..X"],["XXX","X..","X..","XXX","..X","..X","XXX"],["XXX","X..","X..","XXX","X.X","X.X","XXX"],["XXX","..X","..X","..X","..X","..X","..X"],["XXX","X.X","X.X","XXX","X.X","X.X","XXX"],["XXX","X.X","X.X","XXX","..X","..X","XXX"]];
const lr=v=>v<0?-Math.round(-v):Math.round(v);
function ckDim(c,n,d){return ((((c>>16)&255)*n/d|0)<<16)|((((c>>8)&255)*n/d|0)<<8)|((c&255)*n/d|0);}
function ckG(){
  const px=new Uint32Array(2048);
  const g={px,put(x,y,c){if(x>=0&&x<64&&y>=0&&y<32)px[y*64+x]=c;},
    rect(x,y,w,h,c){for(let j=0;j<h;j++)for(let i=0;i<w;i++)g.put(x+i,y+j,c);},
    line(x0,y0,x1,y1,c){const dx=Math.abs(x1-x0),sx=x0<x1?1:-1,dy=-Math.abs(y1-y0),sy=y0<y1?1:-1;let e=dx+dy;for(;;){g.put(x0,y0,c);if(x0===x1&&y0===y1)break;const e2=2*e;if(e2>=dy){e+=dy;x0+=sx;}if(e2<=dx){e+=dx;y0+=sy;}}}};
  return g;
}
function ckW(s,sc){sc=sc||1;return s.length*4*sc-sc;}
function ckText(g,s,x,y,col,sc){
  sc=sc||1;
  for(const ch of s){const f=CK_CH.indexOf(ch);if(f>=0&&x>-3*sc&&x<64){const gl=CK_GL[f];for(let i=0;i<15;i++)if(gl&(1<<(14-i)))g.rect(x+(i%3)*sc,y+((i/3)|0)*sc,sc,sc,col);}x+=4*sc;}
}
function ckDate(g,tm,lang,cx,y,col){const b=CK_DAYN[lang][tm.wd]+" "+tm.day;ckText(g,b,(cx-ckW(b)/2)|0,y,col);}
function ckGlyph(g,d,x,y,w,h,font,c){
  d=d%10;
  if(font<=0||font>=4){
    const gl=CK_GL[d];
    for(let i=0;i<15;i++)if(gl&(1<<(14-i))){const cx=i%3,cy=(i/3)|0;g.rect(x+((cx*w/3)|0),y+((cy*h/5)|0),(((cx+1)*w/3)|0)-((cx*w/3)|0),(((cy+1)*h/5)|0)-((cy*h/5)|0),c);}
    return;
  }
  const big=h>=14,t=font===2?(h>=22?4:big?3:2):(big&&font===3?2:1),sh=font===3?(h>=22?5:big?3:1):0,W=w-t-sh,H=h-t;
  for(const q of CK_SG[d]){
    const xa=x+lr(q[0]*W)+lr(sh*(1-q[1]/2)),ya=y+lr(q[1]/2*H),xb=x+lr(q[2]*W)+lr(sh*(1-q[3]/2)),yb=y+lr(q[3]/2*H);
    for(let oy=0;oy<t;oy++)for(let ox=0;ox<t;ox++)g.line(xa+ox,ya+oy,xb+ox,yb+oy,c);
  }
}
function ckSeg(g,x,y,w,h,s,d,on,off){
  const m=CK_M7[d%10],hh=((h-3*s)/2)|0,sg=(k,sx,sy,sw,sh)=>g.rect(x+sx,y+sy,sw,sh,(m>>k)&1?on:off);
  sg(0,s,0,w-2*s,s);sg(1,w-s,s,s,hh);sg(2,w-s,2*s+hh,s,hh);sg(3,s,h-s,w-2*s,s);sg(4,0,2*s+hh,s,hh);sg(5,0,s,s,hh);sg(6,s,s+hh,w-2*s,s);
}
function ckHand(g,cx,cy,ang,len,c,tail){
  tail=tail||0;const a=ang*0.01745329,dx=Math.sin(a),dy=-Math.cos(a);
  g.line(cx-lr(dx*tail),cy-lr(dy*tail),cx+lr(dx*len),cy+lr(dy*len),c);
}
function ckFace(g,cx,cy,r,ring,all,tickc,major){
  if(ring)for(let a=0;a<360;a+=2)g.put(cx+lr(Math.sin(a*0.01745329)*r),cy-lr(Math.cos(a*0.01745329)*r),0x2A2F40);
  for(let h=0;h<12;h++){
    const mj=h%3===0;if(!all&&!mj)continue;
    const a=h*30*0.01745329,r0=mj?r-3:r-1;
    g.line(cx+lr(Math.sin(a)*r0),cy-lr(Math.cos(a)*r0),cx+lr(Math.sin(a)*r),cy-lr(Math.cos(a)*r),mj?major:tickc);
  }
}
function ckColon(g,x,y1,y2,s,c){g.rect(x,y1,s,s,c);g.rect(x,y2,s,s,c);}
function ckPaint(style,colon,h12,tm,lang,font,pal,key){
  if(style===8)return ckWx(tm,lang,font,pal,colon,h12,key||'x',window.CKW);
  const g=ckG(),c1=pal[0],c2=pal[1],c3=pal[2];
  const sec=tm.s,mi=tm.m+sec/60,ho=(tm.h%12)+mi/60;
  let h=tm.h;if(h12){h%=12;if(h===0)h=12;}
  const d=[(h/10)|0,h%10,(tm.m/10)|0,tm.m%10];
  let b;
  if(style===0){  // Tetris: disegno fisso (sul pannello e' animato)
    const X=[2,16,36,50];
    for(let i=0;i<4;i++){
      if(h12&&i===0&&h<10)continue;
      const f=CK_FT[d[i]],col=CK_PIECE[(i*2+d[i])%7];
      for(let r=0;r<7;r++)for(let k=0;k<3;k++)if(f[r][k]==="X"){g.rect(X[i]+k*4,2+r*4,4,4,ckDim(col,1,2));g.rect(X[i]+k*4,2+r*4,3,3,col);}
    }
    if(colon){g.rect(30,10,4,4,ckDim(0xFFE600,1,2));g.rect(30,10,3,3,0xFFE600);g.rect(30,18,4,4,ckDim(0xFFE600,1,2));g.rect(30,18,3,3,0xFFE600);}
    return g.px;
  }
  if(style===1){
    const X=[3,17,37,51];for(let i=0;i<4;i++)ckGlyph(g,d[i],X[i],2,11,18,font,c1);
    if(colon)ckColon(g,31,6,13,2,c2);
    b=CK_DAYN[lang][tm.wd]+" "+tm.day+" "+CK_MONN[lang][tm.mon];ckText(g,b,((64-ckW(b))/2)|0,23,c2);
    g.rect(0,30,64,1,ckDim(c3,1,8));g.rect(0,30,((sec*64/60)|0)+1,1,c3);
  }else if(style===2){
    const X=[3,17,37,51];for(let i=0;i<4;i++)ckSeg(g,X[i],3,11,19,2,d[i],c1,ckDim(c1,1,12));
    if(colon)ckColon(g,31,8,15,2,c1);
    ckDate(g,tm,lang,32,25,c2);
    for(let i=0;i<60;i++)g.put(2+i,30,i<=sec?c3:ckDim(c3,1,12));
  }else if(style===3){
    const X=[1,12,27,38];for(let i=0;i<4;i++)ckGlyph(g,d[i],X[i],3,9,15,font,c1);
    if(colon)ckColon(g,22,6,12,2,c1);
    ckGlyph(g,(sec/10)|0,50,8,6,10,font,c2);ckGlyph(g,sec%10,57,8,6,10,font,c2);
    ckDate(g,tm,lang,32,22,c3);
    g.rect(0,30,64,1,ckDim(c3,1,8));g.rect(0,30,((sec*64/60)|0)+1,1,c3);
  }else if(style===4){
    ckFace(g,16,16,15,true,true,0x6A6F80,c1);
    ckHand(g,16,16,ho*30,7,c1);ckHand(g,16,16,mi*6,11,c2);ckHand(g,16,16,sec*6,13,c3,3);g.rect(15,15,2,2,0xFFD200);
    const X=[33,40,51,58];for(let i=0;i<4;i++)ckGlyph(g,d[i],X[i],4,6,11,font,c1);
    if(colon)ckColon(g,47,7,11,2,c2);
    ckDate(g,tm,lang,48,20,c2);const mo=CK_MONN[lang][tm.mon];ckText(g,mo,(48-ckW(mo)/2)|0,26,ckDim(c2,1,2));
  }else if(style===5){
    ckFace(g,16,16,15,false,false,0,c1);
    for(let k=0;k<2;k++){ckHand(g,16+k,16,ho*30,7,c1);ckHand(g,16+k,16,mi*6,11,c2);}
    const a=sec*6*0.01745329;g.rect(15+lr(Math.sin(a)*13),15-lr(Math.cos(a)*13),2,2,c3);
    b=""+tm.day;ckText(g,b,(49-ckW(b,3)/2)|0,6,c2,3);
    const dn=CK_DAYN[lang][tm.wd];ckText(g,dn,(49-ckW(dn)/2)|0,24,c1);
  }else if(style===6){
    ckFace(g,15,15,13,true,true,0x6A6F80,c1);
    ckHand(g,15,15,ho*30,6,c1);ckHand(g,15,15,mi*6,10,c2);ckHand(g,15,15,sec*6,11,c3,2);g.put(15,15,0xFFD200);
    const X=[33,40,51,58];for(let i=0;i<4;i++)ckGlyph(g,d[i],X[i],3,6,11,font,c1);
    if(colon)ckColon(g,47,6,10,2,c2);
    b=CK_DAYN[lang][tm.wd]+" "+tm.day;ckText(g,b,33,18,c2);
    ckText(g,CK_MONN[lang][tm.mon],33,25,ckDim(c2,1,2));
  }else{
    const X=[1,16,36,51];for(let i=0;i<4;i++)ckGlyph(g,d[i],X[i],1,13,28,font,i<2?c1:c2);
    if(colon)ckColon(g,31,9,19,3,c1);
    g.rect(0,31,64,1,ckDim(c3,1,8));g.rect(0,31,((sec*64/60)|0)+1,1,c3);
  }
  return g.px;
}
function ckDraw(cv,px,cell){
  const x=cv.getContext("2d"),r=cell*0.45;
  x.fillStyle="#000";x.fillRect(0,0,cv.width,cv.height);
  for(let y=0;y<32;y++)for(let i=0;i<64;i++){
    const v=px[y*64+i];if(!v)continue;
    x.fillStyle="rgb("+((v>>16)&255)+","+((v>>8)&255)+","+(v&255)+")";
    x.beginPath();x.arc(i*cell+cell/2,y*cell+cell/2,r,0,6.2832);x.fill();
  }
}
function ckPal(st){
  if($("ccu").checked)return [hexRGB($("cc1").value),hexRGB($("cc2").value),hexRGB($("cc3").value)];
  return CK_DEF[st].slice();
}
function ckNow(){const n=new Date();return {h:n.getHours(),m:n.getMinutes(),s:n.getSeconds(),wd:n.getDay(),day:n.getDate(),mon:n.getMonth(),ms:n.getMilliseconds()};}
function hexRGB(v){return parseInt(v.slice(1),16);}
function ckBuild(){
  const box=$("cktiles");box.innerHTML="";
  for(let st=0;st<9;st++){
    const d=el("div","ckt"),c=document.createElement("canvas");c.width=128;c.height=64;c.dataset.st=st;
    d.appendChild(c);d.appendChild(el("span","",t("ck"+st)));
    d.onclick=()=>{$("cst").value=st;ckRefresh();};
    box.appendChild(d);
  }
  ckRefresh();
}
function ckRefresh(){
  const tm=ckNow(),h12=$("fmt").value==="12",lang=+$("lang").value||0,font=+$("cfn").value||0,sel=+$("cst").value||0;
  document.querySelectorAll("#cktiles .ckt").forEach(d=>{
    const c=d.firstChild,st=+c.dataset.st;
    d.classList.toggle("on",st===sel);
    d.lastChild.textContent=t("ck"+st);
    ckDraw(c,ckPaint(st,true,h12,tm,lang,font,ckPal(st),'t'),2);
  });
  const pv=$("ckpv");
  if(pv)ckDraw(pv,ckPaint(sel,tm.ms<500,h12,tm,lang,font,ckPal(sel),'p'),6);
}
setInterval(()=>{if(+$("cst").value===8&&$("ckpv")){const tm=ckNow();ckDraw($("ckpv"),ckPaint(8,tm.ms<500,$("fmt").value==="12",tm,+$("lang").value||0,+$("cfn").value||0,ckPal(8),'p'),6);}},80);
setInterval(()=>{if($("cktiles")&&$("cktiles").children.length)ckRefresh();},250);
["cst","cfn","ccu","cc1","cc2","cc3","fmt","lang"].forEach(i=>{const e=$(i);if(e){e.addEventListener("change",ckRefresh);e.addEventListener("input",ckRefresh);}});
function ccvis(){$("ccbox").style.display=$("ccu").checked?"grid":"none";}
$("ccu").onchange=ccvis;

// ---- Stile 8: Tetris meteo (port di clockwx.h) ----
const WXC=13,WXR=8;
const WX_SH=[[[0,0],[1,0],[2,0],[3,0]],[[0,0],[1,0],[0,1],[1,1]],[[0,0],[1,0],[2,0],[1,1]],[[1,0],[2,0],[0,1],[1,1]],[[0,0],[1,0],[1,1],[2,1]],[[0,0],[0,1],[1,1],[2,1]],[[2,0],[0,1],[1,1],[2,1]]];
const WX_PC=[0x00E1FF,0xFFE600,0xC83CFF,0x28EB46,0xFF2828,0x3264FF,0xFF8C00];
const WX_STS={};
function wxRnd(s){s.rng=(Math.imul(s.rng,1664525)+1013904223)>>>0;return s.rng>>>8;}
function wxCells(pc,rot){
  let c=WX_SH[pc].map(p=>p.slice()),mx=99,my=99;
  for(const p of c){for(let r=0;r<rot;r++){const nx=-p[1],ny=p[0];p[0]=nx;p[1]=ny;}mx=Math.min(mx,p[0]);my=Math.min(my,p[1]);}
  return c.map(p=>[p[0]-mx,p[1]-my]);
}
function wxFit(s,c,x,y){for(const p of c){const xx=x+p[0],yy=y+p[1];if(xx<0||xx>=WXC||yy>=WXR)return false;if(yy>=0&&s.g[yy][xx])return false;}return true;}
function wxLand(s,c,x){if(!wxFit(s,c,x,0))return -1;let y=0;while(wxFit(s,c,x,y+1))y++;return y;}
function wxLock(s){
  for(const p of wxCells(s.pc,s.rot)){const yy=s.yf+p[1],xx=s.cf+p[0];if(yy>=0&&yy<WXR&&xx>=0&&xx<WXC)s.g[yy][xx]=s.pc+1;}
  for(let r=WXR-1;r>=0;r--){
    if(!s.g[r].every(v=>v))continue;
    for(let y=r;y>0;y--)s.g[y]=s.g[y-1].slice();
    s.g[0]=new Array(WXC).fill(0);r++;
  }
  s.act=false;
}
function wxSpawn(s,now){
  s.pc=wxRnd(s)%7;
  for(let at=0;at<2;at++){
    let best=-1e5,br=0,bx=0,by=-1;
    for(let rot=0;rot<4;rot++){
      const c=wxCells(s.pc,rot);
      for(let x=0;x<WXC;x++){
        const y=wxLand(s,c,x);if(y<0)continue;
        let bottom=0,holes=0;
        for(const p of c)bottom=Math.max(bottom,y+p[1]);
        for(const p of c){
          if(c.some(q=>q[0]===p[0]&&q[1]>p[1]))continue;
          for(let yy=y+p[1]+1;yy<WXR&&!s.g[yy][x+p[0]];yy++)holes++;
        }
        const sc=bottom*10-holes*25+(wxRnd(s)%8);
        if(sc>best){best=sc;br=rot;bx=x;by=y;}
      }
    }
    if(by>=2||at===1){s.rot=br;s.cf=bx;s.yf=by<0?0:by;break;}
    s.g=Array.from({length:WXR},()=>new Array(WXC).fill(0));
  }
  s.c0=5;s.t0=now;s.act=true;
}
function wxStep(s,now,sec){
  if(!s.init){
    s.g=Array.from({length:WXR},()=>new Array(WXC).fill(0));s.rng=(now*2654435761)>>>0;
    for(let i=0;i<9;i++){wxSpawn(s,now);wxLock(s);}
    s.init=true;s.lastSec=-1;
  }
  if(sec!==s.lastSec){if(s.act)wxLock(s);wxSpawn(s,now);s.lastSec=sec;}
}
function wxKind(c){if(c<=1)return 0;if(c===2)return 1;if(c===3)return 2;if(c===45||c===48)return 6;if((c>=51&&c<=67)||(c>=80&&c<=82))return 3;if((c>=71&&c<=77)||c===85||c===86)return 4;if(c>=95)return 5;return 2;}
const WX_COL={Y:0xFFC81E,W:0xE6EBF5,G:0x96A0B4,B:0x3C8CFF,S:0xFFFFFF,L:0xFFE632};
function wxBmp(g,rows,x,y){rows.forEach((r,j)=>{for(let i=0;i<r.length;i++)if(r[i]!=='.')g.put(x+i,y+j,WX_COL[r[i]]);});}
const WX_CL11=["...WWWW....","..WWWWWW.W.",".WWWWWWWWWW","WWWWWWWWWWW","WWWWWWWWWWW",".WWWWWWWWW."],WX_CL9=["..WWW....",".WWWWWW..","WWWWWWWWW",".WWWWWWW."];
function wxDisc(g,cx,cy,r2,c){for(let dy=-6;dy<=6;dy++)for(let dx=-6;dx<=6;dx++)if(dx*dx+dy*dy<=r2)g.put(cx+dx,cy+dy,c);}
function wxIconBig(g,k,x,y){
  const Y=WX_COL.Y;
  if(k===0){wxDisc(g,x+5,y+5,10,Y);for(let i=4;i<=5;i++){g.put(x+5,y+5-i,Y);g.put(x+5,y+5+i,Y);g.put(x+5-i,y+5,Y);g.put(x+5+i,y+5,Y);}for(const a of[-1,1])for(const b of[-1,1])g.put(x+5+4*a,y+5+4*b,Y);}
  else if(k===1){wxDisc(g,x+3,y+3,6,Y);g.put(x+3,y,Y);g.put(x,y+3,Y);wxBmp(g,WX_CL9,x+2,y+5);}
  else if(k===2)wxBmp(g,WX_CL11,x,y+2);
  else if(k===6){for(let j=0;j<5;j++)wxBmp(g,[(j%2?"GGGGGGGGGGG":".GGGGGGGGG.")],x,y+1+j*2);}
  else{wxBmp(g,WX_CL11,x,y);
    if(k===3)wxBmp(g,["..B..B..B..",".B..B..B...","..B..B..B.."],x,y+7);
    else if(k===4)wxBmp(g,["..S..S..S..",".S..S..S...","..S..S..S.."],x,y+7);
    else wxBmp(g,["....LLL....","...LLL.....","....LLLL...",".....LL...."],x,y+7);}
}
function wxIconSmall(g,k,x,y){
  const Y=WX_COL.Y;
  if(k===0){wxDisc(g,x+4,y+2,5,Y);g.put(x,y+2,Y);g.put(x+8,y+2,Y);g.put(x+1,y,Y);g.put(x+7,y,Y);g.put(x+1,y+4,Y);g.put(x+7,y+4,Y);}
  else if(k===1)wxBmp(g,["YY.WWW...","YYWWWWWW.",".WWWWWWWW","..WWWWWW.","........."],x,y);
  else if(k===6)wxBmp(g,[".GGGGGGG.",".........","GGGGGGGGG",".........",".GGGGGGG."],x,y);
  else{wxBmp(g,WX_CL9,x,y);
    if(k===3)wxBmp(g,[".B..B..B."],x,y+4);else if(k===4)wxBmp(g,[".S..S..S."],x,y+4);else if(k===5)wxBmp(g,["...LL...."],x,y+4);}
}
function wxText(g,s,x,y,col,xmin,xmax){
  for(const ch0 of s){const ch=ch0.toUpperCase(),f=CK_CH.indexOf(ch);
    if(f>=0&&x+3>=xmin&&x<=xmax){const gl=CK_GL[f];for(let i=0;i<15;i++)if(gl&(1<<(14-i))){const px=x+i%3;if(px>=xmin&&px<=xmax)g.put(px,y+((i/3)|0),col);}}
    x+=4;}
}
function wxTemp(g,ok,v,xr,y,col){
  const b=ok?String(v):"--",x=xr-3-(b.length*4-1);
  ckText(g,b,x,y,col);if(ok)g.rect(xr-1,y,2,2,col);
}
function ckWx(tm,lang,font,pal,colon,h12,key,wx){
  const g=ckG(),now=performance.now();
  const st=WX_STS[key]||(WX_STS[key]={});
  wxStep(st,now,tm.s);
  const w=wx&&wx.ok?wx:{ok:true,name:"Modena",t:24,k:3,fc:true,fx:[18,16],fk:[61,95]};
  const LAB=0x3C9BFF,NAME=0x6CC8FF,WH=0xFFFFFF;
  ckText(g,"TIME",2,0,LAB);
  const nm=w.name||"WEATHER",wpx=nm.length*4-1,x0=22,wid=42;let xs;
  if(wpx<=wid)xs=x0+((wid-wpx)>>1);
  else{const steps=wpx-wid,T=70,P=800,cyc=2*(steps*T+P),i=Math.floor(now%cyc);let off;
    if(i<P)off=0;else if(i<P+steps*T)off=Math.floor((i-P)/T);else if(i<2*P+steps*T)off=steps;else off=steps-Math.floor((i-(2*P+steps*T))/T);xs=x0-off;}
  wxText(g,nm,xs,0,NAME,x0,63);
  let h=tm.h;if(h12){h%=12;if(h===0)h=12;}
  const d=[(h12&&h<10)?-1:(h/10)|0,h%10,(tm.m/10)|0,tm.m%10],X=[3,11,24,32];
  for(let i=0;i<4;i++)if(d[i]>=0)ckGlyph(g,d[i],X[i],6,7,10,font,i<2?pal[0]:pal[1]);
  if(colon){g.rect(20,8,2,2,pal[2]);g.rect(20,12,2,2,pal[2]);}
  wxIconBig(g,wxKind(w.k),42,5);
  wxTemp(g,true,w.t,63,8,WH);
  for(let r=0;r<WXR;r++)for(let c=0;c<WXC;c++)if(st.g[r][c])g.rect(1+c*2,16+r*2,2,2,WX_PC[st.g[r][c]-1]);
  if(st.act){const ms=now-st.t0,fx=Math.min(1,ms/300),fy=Math.min(1,ms/800);
    const cx=st.c0+Math.round((st.cf-st.c0)*fx),cy=Math.round(st.yf*fy);
    for(const p of wxCells(st.pc,st.rot))g.rect(1+(cx+p[0])*2,16+(cy+p[1])*2,2,2,WX_PC[st.pc]);}
  const CX=[28,40,52];
  for(let i=0;i<3;i++){
    const lab=CK_DAYN[lang][(tm.wd+i)%7];
    ckText(g,lab,CX[i]+((11-(lab.length*4-1))>>1),17,0x46C8FF);
    const ok=i===0?true:!!w.fc,code=i===0?w.k:(w.fk||[])[i-1],tv=i===0?w.t:(w.fx||[])[i-1];
    if(ok&&tv!==undefined){wxIconSmall(g,wxKind(code),CX[i]+1,22);wxTemp(g,true,tv,CX[i]+11,27,WH);}
    g.rect(CX[i]-1,17,1,15,0x1E5A96);
  }
  return g.px;
}
