import struct, sys, numpy as np
def read_wav(p):
    d=open(p,'rb').read(); i=12; fmt=None
    while i<len(d):
        cid=d[i:i+4]; sz=struct.unpack_from('<I',d,i+4)[0]; body=d[i+8:i+8+sz]
        if cid==b'fmt ': fmt=struct.unpack_from('<HHIIHH',body)
        if cid==b'data': break
        i+=8+sz+(sz&1)
    tag,ch,sr,_,_,bits=fmt
    if tag==3: a=np.frombuffer(body,dtype='<f4').astype(np.float64)
    elif bits==24:
        raw=np.frombuffer(body,dtype=np.uint8).reshape(-1,3).astype(np.int32)
        v=raw[:,0]|(raw[:,1]<<8)|(raw[:,2]<<16); v=np.where(v&0x800000,v-0x1000000,v); a=v/8388608.0
    elif bits==16: a=np.frombuffer(body,dtype='<i2')/32768.0
    else: raise SystemExit('fmt %s'%(fmt,))
    return a.reshape(-1,ch),sr,bits,tag
d=sys.argv[1]
x,sr,_,_=read_wav(d+'/input.wav'); ir,_,_,_=read_wav(d+'/ir.wav'); y,sry,bits,tag=read_wav(d+'/'+(sys.argv[2] if len(sys.argv)>2 else 'out/render_session_ir.wav'))
g=10**(-13/20)
exp=np.stack([np.convolve(x[:,c],ir[:,c])[:len(x)] for c in range(2)],axis=1)*g
n=min(len(exp),len(y)); print('sr',sry,'bits',bits,'frames in/out',len(x),len(y))
e=exp[:n]; o=y[:n]
skip=2000
err=o[skip:]-e[skip:]
peak=np.abs(e[skip:]).max()
print('peak ref %.5f  max err %.6f  (%.1f dB re peak)  RMS err %.1f dB'%(peak,np.abs(err).max(),20*np.log10(np.abs(err).max()/peak+1e-12),20*np.log10(np.sqrt((err**2).mean())/np.sqrt((e[skip:]**2).mean())+1e-12)))
dry=x[:n]*g
print('RMS ratio out/dry-ref', np.sqrt((o[skip:]**2).mean())/np.sqrt((dry[skip:]**2).mean()))
print('--- гипотезы')
def fit(name,ref):
    r=ref[skip:n]; oo=o[skip:]
    k=(oo*r).sum()/(r*r).sum()
    res=oo-k*r
    print('%-28s best gain %.4f  residual %.1f dB'%(name,k,20*np.log10(np.sqrt((res**2).mean())/np.sqrt((oo**2).mean())+1e-12)))
fit('dry',x[:n])
fit('conv(L,R)',exp)
irl=ir[:,0]
fit('conv with L ir both ch',np.stack([np.convolve(x[:,c],irl)[:len(x)] for c in range(2)],axis=1))
fit('conv with ir swapped',np.stack([np.convolve(x[:,c],ir[:,1-c])[:len(x)] for c in range(2)],axis=1))
print('L/R out identical?', np.abs(o[:,0]-o[:,1]).max())
print('--- задержка/поканально')
for c in range(2):
    best=None
    for lag in range(-300,301):
        a=o[skip+300:-400,c]; b=exp[skip+300+lag:len(exp)-400+lag,c][:len(a)]
        if len(b)!=len(a): continue
        k=(a*b).sum()/(b*b).sum(); res=a-k*b; r=np.sqrt((res**2).mean())/np.sqrt((a**2).mean())
        if best is None or r<best[0]: best=(r,lag,k)
    print('ch',c,'best lag',best[1],'gain %.4f'%best[2],'residual %.1f dB'%(20*np.log10(best[0])))
print('--- ошибка по окнам 0.25 с (dB re RMS ref)')
w=12000
row=[]
for s0 in range(0,n-w+1,w):
    a=o[s0:s0+w]; b=exp[s0:s0+w]
    row.append('%.0f'%(20*np.log10(np.sqrt(((a-b)**2).mean())/np.sqrt((b**2).mean())+1e-12)))
print(' '.join(row))
