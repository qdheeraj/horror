#pragma once
// Tone mapping happens at the end of the material shader so an RGBA8 target is enough on every GLES3 device.
static const char* GLSL_HEAD = "#version 300 es\nprecision highp float;precision highp int;precision highp sampler2DArray;precision highp sampler2DShadow;\n";

static const char* VS_WORLD = R"(
layout(location=0) in vec3 aPos; layout(location=1) in vec4 aNrm; layout(location=2) in vec2 aUv; layout(location=3) in vec4 aCol; layout(location=4) in vec4 aMat;
uniform mat4 uVP, uModel; out vec3 vP, vN; out vec2 vUv; out vec4 vCol; flat out vec4 vMat;
void main(){ vec4 w=uModel*vec4(aPos,1.); vP=w.xyz; vN=mat3(uModel)*aNrm.xyz; vUv=aUv; vCol=aCol; vMat=aMat; gl_Position=uVP*w; }
)";

static const char* VS_SKIN = R"(
layout(location=0) in vec3 aPos; layout(location=1) in vec4 aNrm; layout(location=2) in vec2 aUv; layout(location=3) in vec4 aBone; layout(location=4) in vec4 aWgt;
uniform mat4 uVP; uniform vec4 uBones[75]; out vec3 vP, vN; out vec2 vUv; out vec4 vCol; flat out vec4 vMat;
void main(){
  ivec4 b=ivec4(aBone+.5)*3;
  vec4 r0=uBones[b.x]*aWgt.x+uBones[b.y]*aWgt.y+uBones[b.z]*aWgt.z+uBones[b.w]*aWgt.w;
  vec4 r1=uBones[b.x+1]*aWgt.x+uBones[b.y+1]*aWgt.y+uBones[b.z+1]*aWgt.z+uBones[b.w+1]*aWgt.w;
  vec4 r2=uBones[b.x+2]*aWgt.x+uBones[b.y+2]*aWgt.y+uBones[b.z+2]*aWgt.z+uBones[b.w+2]*aWgt.w;
  vec4 p=vec4(aPos,1.); vP=vec3(dot(r0,p),dot(r1,p),dot(r2,p)); vN=vec3(dot(r0.xyz,aNrm.xyz),dot(r1.xyz,aNrm.xyz),dot(r2.xyz,aNrm.xyz));
  vUv=aUv; vCol=vec4(1.); vMat=vec4(0.); gl_Position=uVP*vec4(vP,1.);
}
)";

// shared lighting: up to 8 point lights plus one shadowed spot
static const char* FS_LIGHT = R"(
in vec3 vP, vN; in vec2 vUv; in vec4 vCol; flat in vec4 vMat; out vec4 oCol;
uniform vec4 uCam, uAmb, uAmbDn, uFog, uLP[8], uLC[8], uSpP, uSpD, uSpC, uMisc; uniform mat4 uSpVP; uniform sampler2DShadow uShadow; uniform int uNL;
// uMisc: x time, y zombie eyes, z glass, w exposure
float hash(vec2 p){ p=fract(p*vec2(123.34,456.21)); p+=dot(p,p+45.32); return fract(p.x*p.y); }
float shadow(vec3 P, vec3 N){
  vec4 q=uSpVP*vec4(P+N*.018,1.); if(q.w<=0.) return 1.; vec3 s=q.xyz/q.w*.5+.5; if(s.x<0.||s.y<0.||s.x>1.||s.y>1.||s.z>1.) return 1.;
  s.z-=.0006; float t=1./1024., r=0.;
#ifdef HIGHQ
  float a=hash(gl_FragCoord.xy)*6.283; mat2 m=mat2(cos(a),sin(a),-sin(a),cos(a));
  for(int i=0;i<6;i++){ float f=float(i)*2.4; r+=texture(uShadow,vec3(s.xy+m*vec2(cos(f),sin(f))*sqrt(float(i)+.5)*.9*t,s.z)); } return r/6.;
#else
  return texture(uShadow,s);
#endif
}
void lamp(vec3 L, vec3 C, vec3 N, vec3 V, float gl, float wrap, inout vec3 dif, inout vec3 spc){
  float nl=dot(N,L); float d=max((nl+wrap)/(1.+wrap),0.); dif+=C*d; if(nl<=0.) return;
  vec3 H=normalize(L+V); float nh=max(dot(N,H),0.), e=exp2(1.+gl*9.); spc+=C*nl*pow(nh,e)*(e+8.)*.012*(.25+.75*gl);
}
vec3 light(vec3 P, vec3 N, vec3 alb, float gl, float metal, float ao, float wrap){
  vec3 V=normalize(uCam.xyz-P), dif=vec3(0.), spc=vec3(0.);
  for(int i=0;i<uNL;i++){
    vec3 d=uLP[i].xyz-P; float r=uLP[i].w, l2=dot(d,d); if(l2>r*r) continue; float l=sqrt(l2), w=1.-(l2*l2)/(r*r*r*r);
    lamp(d/max(l,.001),uLC[i].rgb*w*w/(1.+l2*1.1),N,V,gl,wrap,dif,spc);
  }
  if(uSpC.w>0.){ vec3 d=uSpP.xyz-P; float l2=dot(d,d), r=uSpP.w; if(l2<r*r){ float l=sqrt(l2); vec3 L=d/max(l,.001); float c=dot(-L,uSpD.xyz);
    float k=smoothstep(uSpD.w,mix(uSpD.w,1.,.45),c); k=k*(.55+.45*smoothstep(mix(uSpD.w,1.,.55),1.,c)); if(k>0.){ float w=1.-(l2*l2)/(r*r*r*r);
    lamp(L,uSpC.rgb*k*w*w/(1.+l2*uSpC.w)*shadow(P,N),N,V,gl,wrap,dif,spc);} } }
  float up=N.y*.5+.5, fr=pow(1.-max(dot(N,V),0.),5.);
  vec3 amb=mix(uAmbDn.rgb,uAmb.rgb,up)*ao*ao; dif=dif*mix(.45,1.,ao)+amb;
  vec3 F=mix(vec3(.04),alb,metal);
  return alb*(1.-metal*.8)*dif+spc*F*mix(.4,1.,ao)*4.+amb*(F+fr*.35*gl)*gl*1.5;
}
vec3 finish(vec3 c, vec3 P){
  float d=length(P-uCam.xyz); float f=1.-exp(-pow(d*uFog.w,1.5)); c=mix(c,uFog.rgb,f);
  c*=uMisc.w; c=(c*(2.51*c+.03))/(c*(2.43*c+.59)+.14); return pow(clamp(c,0.,1.),vec3(1./2.2));
}
)";

static const char* FS_WORLD = R"(
uniform sampler2DArray uAlb, uNrmT;
void main(){
  vec3 N=normalize(vN); float layer=floor(vMat.x*255.+.5), gl=vMat.y, em=vMat.z, metal=vMat.w;
  vec4 t=texture(uAlb,vec3(vUv,layer)); vec3 alb=t.rgb*t.rgb*vCol.rgb*vCol.rgb*1.15; float a=1.;
#ifdef HIGHQ
  if(uMisc.z<.5){ vec3 n=texture(uNrmT,vec3(vUv,layer)).xyz*2.-1.; vec3 dx=dFdx(vP), dy=dFdy(vP); vec2 ux=dFdx(vUv), uy=dFdy(vUv);
    vec3 T=dx*uy.y-dy*ux.y, B=dy*ux.x-dx*uy.x; float m=inversesqrt(max(max(dot(T,T),dot(B,B)),1e-12)); N=normalize(T*m*n.x+B*m*n.y+N*max(n.z,.2)); }
#endif
  gl*=mix(.35,1.35,t.a);
  if(uMisc.z>.5){   // wet window glass: beads plus streaks blown back by the slipstream
    vec2 u=vUv*vec2(26.,30.); vec2 g=floor(u); vec2 f=fract(u)-.5; float h=hash(g), dr=smoothstep(.22*h,.0,length(f-vec2(h-.5,hash(g+9.)-.5)*.6));
    float row=floor(vUv.y*46.); float st=smoothstep(.86,1.,hash(vec2(row,3.)))*smoothstep(.35,.0,abs(fract(vUv.x*.8-vUv.y*.35+uMisc.x*(.4+hash(vec2(row,7.)))+hash(vec2(row,1.)))-.5));
    N=normalize(N+vec3(0.,f.y,f.x)*dr*1.6); vec3 V=normalize(uCam.xyz-vP); float fr=pow(1.-abs(dot(N,V)),3.); if(dot(N,V)<0.) N=-N;
    vec3 c=light(vP,N,vec3(.03,.035,.04),.95,0.,1.,0.); a=clamp(.10+fr*.5+dr*.25+st*.12,0.,.8); oCol=vec4(finish(c+vec3(.012,.014,.018)*(dr+st),vP),a); return; }
  vec3 c=light(vP,N,alb,gl,metal,vCol.a,0.); c+=t.rgb*vCol.rgb*em*em*14.;
  oCol=vec4(finish(c,vP),em);
}
)";

static const char* FS_SKIN = R"(
uniform sampler2D uTex; uniform vec4 uTint;
void main(){
  vec4 t=texture(uTex,vUv); if(t.a<.45) discard;
  vec3 N=normalize(vN); if(!gl_FrontFacing) N=-N;
  vec3 alb=t.rgb*t.rgb*uTint.rgb; float gl=.32, em=0.; vec2 q=vUv*vec2(2048.,1024.);
  bool eye=q.x>816.&&q.x<920.&&q.y>776.&&q.y<880.;
  if(eye) gl=.97; else if(q.x>1024.) gl=.12; else if(q.x>568.&&q.y>468.&&q.y<768.) gl=.45; else if(alb.r>alb.g*4.) gl=.75;
#ifdef HIGHQ
  if(!eye){ float l=dot(t.rgb,vec3(.33)); vec3 dx=dFdx(vP), dy=dFdy(vP); float hx=dFdx(l), hy=dFdy(l); vec3 r1=cross(dy,N), r2=cross(N,dx); float det=dot(dx,r1); N=normalize(abs(det)*N-sign(det)*(hx*r1+hy*r2)*.006); }
#endif
  float under=mix(.72,1.,clamp(N.y*.5+.75,0.,1.));
  vec3 c=light(vP,N,alb,gl,0.,under,q.x<1024.?.28:.08);
  if(eye&&uMisc.y>0.){ vec3 V=normalize(uCam.xyz-vP); float f=pow(max(dot(N,V),0.),3.); c+=vec3(.55,.50,.32)*f*uMisc.y; em=.25*uMisc.y; }
  c+=uTint.a*vec3(.6,.05,.03);
  oCol=vec4(finish(c,vP),em);
}
)";

static const char* FS_DEPTH_SKIN = "uniform sampler2D uTex; in vec2 vUv; void main(){ if(texture(uTex,vUv).a<.45) discard; }";
static const char* FS_DEPTH = "void main(){}";

// signs, blood, smoke: same lighting as the world, alpha from the sheet, vMat.z = self lit
static const char* VS_SPRITE = R"(
layout(location=0) in vec3 aPos; layout(location=1) in vec4 aNrm; layout(location=2) in vec2 aUv; layout(location=3) in vec4 aCol; layout(location=4) in vec4 aMat;
uniform mat4 uVP; out vec3 vP, vN; out vec2 vUv; out vec4 vCol; flat out vec4 vMat;
void main(){ vUv=aUv; vCol=aCol; vP=aPos; vN=aNrm.xyz; vMat=aMat; gl_Position=uVP*vec4(aPos,1.); }
)";
static const char* FS_SPRITE = R"(
uniform sampler2D uTex;
void main(){ vec4 t=texture(uTex,vUv); vec3 a=t.rgb*t.rgb*vCol.rgb; vec3 N=normalize(vN); if(!gl_FrontFacing) N=-N; vec3 c=light(vP,N,a,vMat.y,0.,1.,.2); c=mix(c,vCol.rgb*3.,vMat.z); oCol=vec4(finish(c,vP),t.a*vCol.a); }
)";

static const char* VS_FULL = "out vec2 vUv; void main(){ vec2 p=vec2(float((gl_VertexID<<1)&2),float(gl_VertexID&2)); vUv=p; gl_Position=vec4(p*2.-1.,0.,1.); }";

static const char* FS_BLOOM = R"(
in vec2 vUv; out vec4 oCol; uniform sampler2D uTex; uniform vec4 uP; // xy step, z threshold pass
void main(){ vec3 s=vec3(0.); float w=0.;
  for(int i=-4;i<=4;i++){ float g=exp(-float(i*i)*.12); vec4 t=texture(uTex,vUv+uP.xy*float(i)); if(uP.z>.5){ float l=max(t.r,max(t.g,t.b)); t.rgb*=smoothstep(.72,1.,l)*.8+t.a; } s+=t.rgb*g; w+=g; }
  oCol=vec4(s/w,1.); }
)";

static const char* FS_POST = R"(
in vec2 vUv; out vec4 oCol; uniform sampler2D uTex, uBloom; uniform vec4 uP, uQ; // P: time, hurt, letterbox, fade   Q: focus blur, aspect, desat, aberration
float hash(vec2 p){ p=fract(p*vec2(123.34,456.21)); p+=dot(p,p+45.32); return fract(p.x*p.y); }
void main(){
  vec2 c=vUv-.5; float r2=dot(c,c); vec2 ab=c*r2*(.006+uQ.w); vec3 o;
  o.r=texture(uTex,vUv+ab).r; o.g=texture(uTex,vUv).g; o.b=texture(uTex,vUv-ab).b;
  if(uQ.x>0.){ vec3 s=vec3(0.); for(int i=0;i<8;i++){ float a=float(i)*.785; s+=texture(uTex,vUv+vec2(cos(a),sin(a)*uQ.y)*uQ.x*(.5+.5*float(i&1))).rgb; } o=mix(o,s/8.,smoothstep(.02,.2,r2)); }
  o+=texture(uBloom,vUv).rgb*.55;
  float l=dot(o,vec3(.3,.59,.11)); o=mix(vec3(l),o,.86-uQ.z); o=mix(o,o*o*(3.-2.*o),.35); o*=mix(vec3(.93,1.0,1.03),vec3(1.04,1.,.95),l);
  float v=1.-smoothstep(.16,.62,r2)*(.72+.25*uP.y); o*=v; o=mix(o,vec3(.34,.02,.01),uP.y*smoothstep(.10,.48,r2)*.75);
  float g=hash(vUv*vec2(917.,613.)+fract(uP.x*7.3))-.5; o+=g*.045*(1.-l*.6);
  float bar=uP.z*.115; if(vUv.y<bar||vUv.y>1.-bar) o=vec3(0.); oCol=vec4(o*uP.w,1.); }
)";

static const char* VS_UI = R"(
layout(location=0) in vec2 aPos; layout(location=1) in vec2 aUv; layout(location=2) in vec4 aCol; layout(location=3) in vec4 aSdf; uniform vec4 uP; out vec2 vUv; out vec4 vCol; out vec4 vS;
void main(){ vUv=aUv; vCol=aCol; vS=aSdf; gl_Position=vec4(aPos.x*uP.x-1.,1.-aPos.y*uP.y,0.,1.); }
)";
// aSdf: half w, half h, radius, border width (<0 = font glyph, border==0 = filled)
static const char* FS_UI = R"(
in vec2 vUv; in vec4 vCol; in vec4 vS; out vec4 oCol; uniform sampler2D uTex;
void main(){ if(vS.w<0.){ oCol=vec4(vCol.rgb,vCol.a*texture(uTex,vUv).r); return; }
  vec2 q=abs(vUv)-vS.xy+vS.z; float d=length(max(q,0.))+min(max(q.x,q.y),0.)-vS.z; float a=clamp(.5-d,0.,1.); if(vS.w>0.) a*=clamp(d+vS.w+.5,0.,1.);
  oCol=vec4(vCol.rgb,vCol.a*a); }
)";
