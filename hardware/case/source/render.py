"""Headless WebGL renderer for the case meshes."""
import base64, json, pickle, sys
import numpy as np
from playwright.sync_api import sync_playwright
from case import THEMES, BUTTONS

PAGE = r"""<!doctype html><meta charset=utf-8><style>html,body{margin:0;background:#fff}canvas{display:block}</style>
<canvas id=c></canvas><script>
const c=document.getElementById('c'),gl=c.getContext('webgl2',{antialias:true,preserveDrawingBuffer:true});
const VS=`#version 300 es
in vec3 p; uniform mat4 M,V,P; uniform vec3 off; out vec3 w; out vec3 o;
void main(){o=p; vec4 q=M*vec4(p+off,1.); w=q.xyz; gl_Position=P*V*q;}`;
const FS=`#version 300 es
precision highp float; in vec3 w; in vec3 o; uniform vec3 col,eye; uniform float glit,lampMode; out vec4 f;
float h(vec3 p){return fract(sin(dot(p,vec3(127.1,311.7,74.7)))*43758.5453);}
void main(){
 vec3 n=normalize(cross(dFdx(w),dFdy(w))); vec3 v=normalize(eye-w); if(dot(n,v)<0.)n=-n;
 vec3 base=col;
 vec3 L1=normalize(vec3(-.45,.55,.7)), L2=normalize(vec3(.7,.1,.5));
 float amb=.46+.14*n.y;
 float d=amb+.46*max(dot(n,L1),0.)+.18*max(dot(n,L2),0.);
 float s=pow(max(dot(n,normalize(L1+v)),0.),40.)*.18;
 vec3 rgb=base*d+s;
 if(glit>.5){ vec3 cell=floor(o/0.55); float r=h(cell), r2=h(cell+17.3), r3=h(cell+5.1);
   rgb*=.78+.44*r;
   vec3 nf=normalize(n+vec3(r2-.5,r3-.5,h(cell+9.)-.5)*.9);
   float sp=pow(max(dot(nf,normalize(L1+v)),0.),18.);
   rgb+=vec3(1.,.95,.8)*sp*.9; if(r>.965) rgb+=vec3(.55,.5,.4); }
 if(lampMode>.5){
   int cx=int(floor((o.x-12.5)/15.)); int cy=int(floor((75.-o.y)/15.));
   int k=cy*5+cx;
   /* a heart drawn on the 5x4 grid */
   bool on = k==1||k==3||(k>=5&&k<=9)||(k>=11&&k<=13)||k==17;
   if(on){ vec2 ctr=vec2(20.+15.*float(cx),67.5-15.*float(cy)); float q=length(o.xy-ctr)/6.5;
     vec3 glow=mix(vec3(1.,.25,.55),vec3(1.,.1,.3),float(cy)/3.);
     rgb=mix(vec3(1.,.86,.9),glow,smoothstep(.05,.8,q)); } }
 f=vec4(min(rgb,vec3(1.)),1.);
}`;
function sh(t,s){const o=gl.createShader(t);gl.shaderSource(o,s);gl.compileShader(o);if(!gl.getShaderParameter(o,gl.COMPILE_STATUS))throw gl.getShaderInfoLog(o);return o}
const pr=gl.createProgram();gl.attachShader(pr,sh(gl.VERTEX_SHADER,VS));gl.attachShader(pr,sh(gl.FRAGMENT_SHADER,FS));gl.linkProgram(pr);gl.useProgram(pr);
const U=n=>gl.getUniformLocation(pr,n);
let meshes=[];
function load(list){ for(const m of list){ const b=atob(m.data),u=new Uint8Array(b.length); for(let i=0;i<b.length;i++)u[i]=b.charCodeAt(i);
  const a=new Float32Array(u.buffer), vao=gl.createVertexArray(); gl.bindVertexArray(vao);
  const buf=gl.createBuffer(); gl.bindBuffer(gl.ARRAY_BUFFER,buf); gl.bufferData(gl.ARRAY_BUFFER,a,gl.STATIC_DRAW);
  const loc=gl.getAttribLocation(pr,'p'); gl.enableVertexAttribArray(loc); gl.vertexAttribPointer(loc,3,gl.FLOAT,false,0,0);
  meshes.push({vao,n:a.length/3,col:m.col,glit:m.glit,group:m.group,lamp:m.lamp}); } }
const mul=(a,b)=>{const r=new Float32Array(16);for(let i=0;i<4;i++)for(let j=0;j<4;j++){let s=0;for(let k=0;k<4;k++)s+=a[k*4+j]*b[i*4+k];r[i*4+j]=s}return r};
const T=(x,y,z)=>new Float32Array([1,0,0,0,0,1,0,0,0,0,1,0,x,y,z,1]);
const Rx=a=>new Float32Array([1,0,0,0,0,Math.cos(a),Math.sin(a),0,0,-Math.sin(a),Math.cos(a),0,0,0,0,1]);
const Ry=a=>new Float32Array([Math.cos(a),0,-Math.sin(a),0,0,1,0,0,Math.sin(a),0,Math.cos(a),0,0,0,0,1]);
const Rz=a=>new Float32Array([Math.cos(a),Math.sin(a),0,0,-Math.sin(a),Math.cos(a),0,0,0,0,1,0,0,0,0,1]);
function view(v){
  c.width=v.w;c.height=v.h;gl.viewport(0,0,v.w,v.h);gl.clearColor(...v.bg,1);gl.clear(gl.COLOR_BUFFER_BIT|gl.DEPTH_BUFFER_BIT);gl.enable(gl.DEPTH_TEST);
  const M=mul(Rx(v.rx),mul(Ry(v.ry),mul(Rz(v.rz||0),T(-v.c[0],-v.c[1],-v.c[2]))));
  const fov=16*Math.PI/180, f=1/Math.tan(fov/2), asp=v.w/v.h, n=50,fa=3000;
  const P=new Float32Array([f/asp,0,0,0,0,f,0,0,0,0,(fa+n)/(n-fa),-1,0,0,2*fa*n/(n-fa),0]);
  gl.uniformMatrix4fv(U('M'),false,M);gl.uniformMatrix4fv(U('V'),false,T(0,0,-v.dist));gl.uniformMatrix4fv(U('P'),false,P);
  gl.uniform3f(U('eye'),0,0,v.dist);
  for(const m of meshes){ if(v.hide&&v.hide.includes(m.group))continue;
    const o=(v.explode&&v.explode[m.group])||[0,0,0]; gl.uniform3f(U('off'),...o);
    gl.uniform3f(U('col'),...m.col);gl.uniform1f(U('glit'),m.glit);gl.uniform1f(U('lampMode'),(v.lit&&m.lamp)?1:0);
    if(m.lamp&&!v.lit)continue;
    if(m.lamp){gl.enable(gl.POLYGON_OFFSET_FILL);gl.polygonOffset(-2,-4);} else gl.disable(gl.POLYGON_OFFSET_FILL);
    gl.bindVertexArray(m.vao);gl.drawArrays(gl.TRIANGLES,0,m.n);}
}
</script>"""


def rgb(h):
    return [int(h[i:i + 2], 16) / 255 for i in (1, 3, 5)]


def meshlist(th, P):
    out = []
    for k, v in P.items():
        if k == 'lamps':
            out.append(dict(col=rgb(th.colours['white'][1]), glit=0, group='front', lamp=1,
                            data=base64.b64encode(v.astype('<f4').tobytes()).decode()))
            continue
        nm, col = k
        if col == 'built':
            continue
        group = 'caps' if nm.startswith('cap') else nm
        _, hexc, gl_ = th.colours[col]
        out.append(dict(col=rgb(hexc), glit=1 if gl_ else 0, group=group, lamp=0,
                        data=base64.b64encode(v.astype('<f4').tobytes()).decode()))
    return out


CENTER = {'1-sweetheart-bow': (50, 61, 0), '2-royal-crown': (50, 65, 0), '3-unicorn-stars': (50, 68, 0),
          '4-flower-garden': (50, 50, 0), '5-royal-unicorn': (50, 70, 0)}


def views(key):
    c = CENTER[key]
    base = dict(c=list(c), w=1400, h=1560, bg=[0.975, 0.955, 0.965], dist=590, rx=-0.34, ry=0.2)
    return {
        'front': dict(base),
        'playing': dict(base, lit=1, bg=[0.13, 0.08, 0.14]),
        'flat': dict(base, rx=0, ry=0),
        'side': dict(base, rx=-0.55, ry=-0.85, w=1400, h=1200, dist=600),
        'back': dict(base, rx=-0.35, ry=3.14159 + 0.3, hide=['caps']),
        'open': dict(base, rx=-0.95, ry=0.45, dist=900, explode={'front': [0, 0, 45], 'caps': [0, 0, 85],
                                                                 'slider': [34, 0, 20], 'back': [0, 0, -35]}),
    }


def render(keys, names, outdir='renders'):
    import os
    os.makedirs(outdir, exist_ok=True)
    with sync_playwright() as p:
        br = p.chromium.launch(args=['--use-gl=angle', '--use-angle=swiftshader', '--enable-unsafe-swiftshader'])
        for th in THEMES:
            if th.key not in keys:
                continue
            P = pickle.load(open(th.key + '.pkl', 'rb'))
            pg = br.new_page()
            errs = []
            pg.on('pageerror', lambda e: errs.append(str(e)))
            pg.set_content(PAGE)
            for m in meshlist(th, P):
                pg.evaluate('m=>load([m])', m)
            for n, v in views(th.key).items():
                if n not in names:
                    continue
                url = pg.evaluate('v=>{view(v);return c.toDataURL("image/png")}', v)
                open(f'{outdir}/{th.key}-{n}.png', 'wb').write(base64.b64decode(url.split(',')[1]))
            if errs:
                print(errs)
            pg.close()
        br.close()


if __name__ == '__main__':
    render(sys.argv[1].split(','), sys.argv[2].split(','))
