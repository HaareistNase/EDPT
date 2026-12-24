from pathlib import Path
import numpy as np

def stellar_disk(depth, direction, fov):
    """Fit the stellar sphere near the light vector, in relative camera units."""
    h,w=depth.shape
    x,y,z=direction
    if z<=0:return None
    focal=h/(2*np.tan(np.radians(fov/2)))
    cx,cy=w/2+focal*x/z,h/2-focal*y/z
    if not (0<=cx<w and 0<=cy<h):return None
    ref=float(depth[int(cy),int(cx)])
    if not 0<ref<2.5e-7:return None
    stride=max(1,h//864)
    sub=depth[::stride,::stride]
    iy,ix=np.where((sub>ref*.7)&(sub<min(2.5e-7,ref*1.3)))
    if ix.size<64:return None
    u=(ix*stride+.5-w/2)/focal
    v=(h/2-iy*stride-.5)/focal
    keep=(u-x/z)**2+(v-y/z)**2<.35**2
    if keep.sum()<64:return None
    scale=ref/sub[iy[keep],ix[keep]]
    points=np.column_stack((u[keep]*scale,v[keep]*scale,scale))
    fit,_,rank,_=np.linalg.lstsq(np.c_[2*points,np.ones(len(points))],
                                 (points*points).sum(1),rcond=None)
    center=fit[:3]
    distance=np.linalg.norm(center)
    radius2=fit[3]+distance**2
    if rank!=4 or not 0<radius2<.09*distance**2:return None
    radius=np.sqrt(radius2)
    axis=center/distance
    error=np.abs(np.linalg.norm(points-center,axis=1)-radius)
    if np.percentile(error,95)>.025*radius:return None
    if np.linalg.norm(axis-direction)>min(.025,.25*radius/distance):return None
    return axis,radius/np.sqrt(distance**2-radius2)

def solar(folder,depth,fov=61.5):
    # PS b2 rows 40/42 contain stellar irradiance and incoming direction.
    # Require a compatible view transform, HDR units and a normalized vector.
    for path in sorted(folder.glob('light-*-ps-b2-*.bin')):
        offset=int(path.stem.split('-')[-2])*16
        if path.stat().st_size<offset+49*16:continue
        b=np.fromfile(path,dtype='<f4',count=196,offset=offset).reshape(-1,4)
        basis=b[2:5,:3]
        if not np.allclose(basis@basis.T,np.eye(3),atol=.001):continue
        if not np.isclose(b[12,3],.025) or not np.isclose(b[0,0]*b[0,1],1):continue
        v=b[42,:3]
        power=b[40,:3]*b[0,0]/np.pi
        if not np.isclose(np.linalg.norm(v),1,atol=.001) or not np.all((power>=0)&(power<1e4)) or not np.any(power):continue
        direction=-basis@v
        # The local DXR mesh cannot always shadow a sealed station.
        disk=stellar_disk(depth,direction,fov)
        tangent=0.
        if disk is not None:
            direction,tangent=disk
            print('Sonnenradius aus Tiefenwerten',round(np.degrees(np.arctan(tangent)),3),'Grad')
        open_sky=float(np.mean((depth>=0)&(depth<2.5e-7)))
        enabled=disk is not None or open_sky>.015
        # A narrow cockpit view can show genuine distant bodies through
        # a small opening. Require a coherent patch, not isolated depth holes.
        if not enabled and (folder/'sky.raw').exists():
            h,w=depth.shape
            far=(depth>=0)&(depth<2.5e-7)
            tiles=far[:h//8*8,:w//8*8].reshape(h//8,8,w//8,8)
            enabled=bool(np.count_nonzero(tiles.all(axis=(1,3)))>=4)
        print('Sonnenwinkel zur Blickachse',round(float(np.degrees(np.arccos(np.clip(direction[2],-1,1)))),2),'Grad')
        print('Sonne',direction.round(4),'RGB',power.round(3),'Himmel',round(100*open_sky,1),'%',enabled)
        return enabled,tuple(direction)+tuple(power),tangent
    print('Keine kompatiblen Sterndaten')
    return False,(0.,0.,1.,0.,0.,0.),0.
