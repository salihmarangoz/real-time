"""The old wardrobe of the dark room, written by Astra 6.3 to our drawing: around 1905, two doors with arched, raised panels, a drawer, quarter columns, a cornice. wardrobe(ident, left, right): a kit.Mesh, metres,
x to the right as one faces it, y up, z towards the viewer (0: front of the body); left, right: how far the doors stand open, degrees"""
import numpy as np
from kit import Mesh, unit, curve, disc


def wardrobe(ident, left=0.0, right=0.0, seed=3):
    # Shop dimensions in millimetres until the final conversion.
    m = Mesh()
    rng = np.random.default_rng(seed)
    pi = np.pi
    X, Y, Z = np.eye(3)

    def line(a, b, step=28):
        return np.linspace(a, b, max(1, int(np.ceil(abs(b-a)/step)))+1)

    def length(p):
        return np.r_[0., np.cumsum(np.linalg.norm(np.diff(p, axis=0), axis=1))]

    def grid(p, n, u, v, part):
        m.grid(p, n, np.stack(np.broadcast_arrays(u, v), -1), part)

    def deform(start, fn):
        # Transform normals by the cofactor of the local deformation.
        for i in range(start, len(m.p)):
            p = m.p[i]
            a, b, c = [(fn(p+.01*d)-fn(p-.01*d))*50 for d in (X,Y,Z)]
            n = m.n[i]
            m.n[i] = unit(n[:,0:1]*np.cross(b,c)+n[:,1:2]*np.cross(c,a)+
                          n[:,2:3]*np.cross(a,b))
            m.p[i] = fn(p)

    def box(lo, hi, grain=1, width=0, mat='paint', r=2, fine=1, step=29):
        # Rounded rectangular solid, including the eight spherical corners.
        lo, hi = np.array(lo,float), np.array(hi,float)
        part = ident(mat)
        r = min(r, .45*min(hi-lo))
        a, b = lo+r, hi-r
        axes = [np.r_[np.linspace(l,x,fine+1)[:-1], line(x,y,step),
                      np.linspace(y,h,fine+1)[1:]]
                for l,h,x,y in zip(lo,hi,a,b)]
        for k in range(3):
            i,j = (k+1)%3,(k+2)%3
            s,t = np.meshgrid(axes[i],axes[j])
            for side in (lo[k],hi[k]):
                p = np.empty(s.shape+(3,))
                p[...,i],p[...,j],p[...,k] = s,t,side
                q = np.clip(p,a,b)
                n = unit(p-q)
                p = q+r*n
                grid(p,n,(p[...,width]-lo[width])/(hi[width]-lo[width]),
                     p[...,grain]-lo[grain],part)

    def turn(at, prof, mat='paint', axis=Y, seg=28):
        prof = list(prof)
        if prof[1][1] == prof[0][1]:
            prof.insert(1,(prof[1][0]*.88,prof[0][1]))
        if prof[-2][1] == prof[-1][1]:
            prof.insert(-1,(prof[-2][0]*.88,prof[-1][1]))
        m.lathe(prof,ident(mat),at,seg,axis)
        m.uv[-1][:,0] /= 2*pi*max(x for x,h in prof)
        m.uv[-1][:,1] = (m.p[-1]-at)@axis

    def tube(path, rad, mat, across=Z, seg=10, caps=True, scale=None):
        q,n = disc(rad,seg)
        m.sweep(q,n,path,ident(mat),across,scale=scale,caps=caps,
                girth=np.linspace(0,1,seg+1))

    def rounded(points, radius=1.7):
        p = np.array(points,float)
        out = [p[0]]
        for a,b,c in zip(p,p[1:],p[2:]):
            d = min(radius,.46*np.linalg.norm(b-a),.46*np.linalg.norm(c-b))
            x,y = b+unit(a-b)*d,b+unit(c-b)*d
            out.extend(np.linspace(out[-1],x,
                       1+int(np.ceil(np.linalg.norm(x-out[-1])/1.9)))[1:-1])
            out.extend([x,(x+2*b+y)/4,y])
        return np.array(out+[p[-1]])

    def trim(points):
        # Three independent faces share their diagonal mitre lines.
        q = rounded(points)
        u = length(q)
        u /= u[-1]
        d = unit(np.diff(q,axis=0))
        n = unit(np.vstack([d[0],d])+np.vstack([d,d[-1]]))
        h,y = q.T
        for side in (0,-1,1):
            part = ident('paint')
            t = line(0,1350 if not side else 610,26)
            t = t[:,None]
            s = t/t[-1]
            if side:
                p = (side*(605+h[:,None])*X+y[:,None]*Y+
                     (-540+s*(540+h))[...,None]*Z)
                normal = side*n[:,1:]*X-n[:,:1]*Y
            else:
                p = ((2*s-1)*(605+h))[...,None]*X+y[:,None]*Y+h[:,None]*Z
                normal = n[:,1:]*Z-n[:,:1]*Y
            grid(p,np.broadcast_to(normal,p.shape),u,t,part)
            if side:
                # End grain against the wall, filled in horizontal strips.
                for (x0,y0),(x1,y1) in zip(q,q[1:]):
                    if y1 <= y0:
                        continue
                    w = np.linspace(0,1,5)
                    xx = -4+np.array([[x0+4],[x1+4]])*w
                    pp = (side*(605+xx[...,None])*X+
                          np.array([y0,y1])[:,None,None]*Y-540*Z)
                    grid(pp,np.broadcast_to(-Z,pp.shape),w,np.zeros_like(xx),part)

    # Bun feet.
    for x in (-518,518):
        for z in (-65,-468):
            prof = [(0,0),(26,0),(29,1),(31,4),(31,7),(29,10),(26,12),
                    (27,15),(35,18),(43,24),(48,31),(50,39),(49,46),
                    (46,52),(40,58),(32,63),(31,66),(36,68),(38,71),
                    (37,74),(35,76),(36,77),(41,79),(43,82),(43,89),
                    (41,91),(0,91)]
            turn((x,0,z),prof,seg=64)

    # Solid cores of the plinth, drawer divider and cornice.
    for a,b in [(90,155),(341,382),(2090,2180)]:
        box((-603,a,-540),(603,b,-2),0,2)

    trim([(-4,90),(32,90),(35,93),(35,108),(32,111),(28,111),
          (28,115),(23,117),(17,122),(14,129),(14,134),(20,137),
          (22,141),(21,145),(16,148),(16,155),(-4,155)])

    trim([(-4,341),(30,341),(30,345),(35,347),(38,351),(38,355),
          (35,359),(30,360),(30,364),(38,370),(40,374),(40,382),(-4,382)])

    trim([(-4,2090),(13,2090),(13,2095),(19,2096),(23,2099),(24,2103),
          (23,2107),(19,2110),(17,2110),(17,2114),(20,2121),(25,2126),
          (34,2129),(40,2129),(40,2134),(61,2134),(61,2151),(55,2151),
          (55,2155),(56,2160),(59,2164),(63,2167),(65,2172),(65,2180),
          (-4,2180)])

    # Drawer opening, cheeks and cavity.
    for s in (-1,1):
        x = s*575
        box((x-30,155,-540),(x+30,341,0),1,2)
    box((-545,155,-540),(545,341,-520),0,1,'raw')

    start = len(m.p)
    box((-542,158,0),(542,338,25),0,1,fine=2)
    box((-516,179,23),(516,317,31),0,1,r=3,fine=2)
    box((-525,168,-482),(525,181,1),0,2,'raw')
    box((-525,181,-482),(525,315,-466),0,1,'raw')
    for s in (-1,1):
        x = 516*s
        box((x-9,181,-466),(x+9,317,1),2,1,'raw')
        x = 310*s
        for dx in (-42,42):
            turn((x+dx,264,30),[(0,0),(15,0),(16,2),(14,4),(9,5),
                 (6,7),(6,14),(8,17),(7,21),(4,23),(0,24)],'brass',Z)
        path = curve([(x+i,264+j,48+k) for i,j,k in
                      [(-42,0,0),(-46,-12,3),(-39,-30,6),(-20,-40,8),
                       (0,-42,9),(20,-40,8),(39,-30,6),(46,-12,3),(42,0,0)]],45)
        tube(path,3.5,'brass',scale=1+.55*np.sin(np.linspace(0,pi,45))**8)
    deform(start,lambda p:p+(.004*p[:,0:1]+.9*(p[:,0:1]/542)**2)*Z
           -.004*p[:,2:3]*X)

    # Carcase, timber lining and frieze.
    box((-605,1980,-540),(605,2090,-515),0,1)
    box((-605,1980,-28),(605,2090,0),0,1,fine=2)
    for s in (-1,1):
        x = s*590
        box((x-15,382,-540),(x+15,2090,-455),1,2)
        box((x-15,382,-145),(x+15,2090,-28),1,2)
        for a,b in ((382,465),(1895,2090)):
            box((x-15,a,-455),(x+15,b,-145),2,1)
        box((x-9,463,-457),(x+9,1897,-143),1,2)
        for z in (-451,-149):
            box((x+s*10-4,463,z-5),(x+s*10+4,1897,z+5),1,2,r=2.5)
        x = s*566
        box((x-13,382,-54),(x+13,1980,0),1,2)
        box((s*591-14,382,-54),(s*591+14,1980,-4),1,2)

        # Engaged shafts with paired astragals at the necks.
        end = [(0,0),(25,0),(27,2),(27,18),(26,21),(23,24),(23,28),
               (27,30),(29,33),(29,37),(27,40),(24,41),(23,44),
               (24,47),(26,49),(26,52),(24,55),(22,58),(22,66),(24,82)]
        shaft = end+[(24-.8*np.sin(pi*t/1598),t)
                     for t in line(82,1516)[1:-1]]
        turn((s*581,382,0),shaft+[(r,1598-h) for r,h in end[::-1]],seg=80)

    # Individual back boards and shelf planks with 3 mm shrinkage gaps.
    edges = np.linspace(-577,577,10)
    for a,b in zip(edges,edges[1:]):
        box((a+1.5,382,-539),(b-1.5,1981,-521),1,0,'raw',1.6)
    for y in (382,1710,1961):
        for a in range(4):
            z = -520+125*a
            box((-576,y,z),(576,y+18,z+122),0,2,'raw',1.6)
    for s in (-1,1):
        box((s*566-10,1679,-510),(s*566+10,1710,-42),2,1,'raw')
        turn((s*576,1602,-277),[(0,0),(31,0),(31,6),(28,10),(20,12),
             (19,26),(17,28),(0,28)],'raw',-s*X)
    turn((-558,1602,-277),[(0,0)]+[(15,t) for t in line(0,1116)]+
         [(0,1116)],'raw',X)

    def panel(l,r,b,h,rise):
        # Offset loops meet at the mitres.
        mid = (l+r)/2

        def arch(x):
            return rise*(1-((x-mid)/((r-l)/2))**2)

        def ring(d,z,side,ns,nt):
            a,c = l+d,r-d
            x = np.linspace(a,c,ns)
            if side<2:
                y = (b+d+0*x) if side==0 else h-d+arch(x)
            else:
                x = np.full(nt,a if side==2 else c)
                y = np.linspace(b+d,h-d+arch(x[0]),nt)
            return np.stack([x,y,np.full_like(x,z)],-1)

        def surface(p,part,ref,bead=None):
            n = unit(np.cross(unit(np.gradient(p,axis=1)),
                              unit(np.gradient(p,axis=0))))
            if np.mean(n@ref)<0:
                n = -n
            if bead is None:
                grid(p,n,(p[...,0]-l)/(r-l),p[...,1]-b,part)
            else:
                grid(p,n,bead[:,None],length(p[0])[None,:],part)

        # Glazing bead with a quirk and a small ovolo.
        q = np.array([[-1,17],[-1,25],[-.5,27],[.5,28],[2,28],
                      [3,27],[3.6,25],[4.5,25],[5.5,26.5],[7,27],
                      [9,26.6],[10.5,25.5],[11.5,24],[12,22],[12,15]])
        for side,ref in enumerate((-Y,Y,-X,X)):
            ns,nt = len(line(l,r,24)),len(line(b,h,24))
            p = np.array([ring(d,z,side,ns,nt) for d,z in q])
            surface(p,ident('paint'),Z,length(q)/length(q)[-1])

        part = ident('paint')
        ns,nt = len(line(l,r)),len(line(b,h+rise))

        def face(d,z):
            bottom,top = [ring(d,z,i,ns,nt) for i in (0,1)]
            t = np.linspace(0,1,nt)[:,None,None]
            return bottom+t*(top-bottom)

        for d,z,sg in [(0,8,-1),(48,22,1)]:
            p = face(d,z)
            grid(p,np.broadcast_to(sg*Z,p.shape),
                 (p[...,0]-l)/(r-l),p[...,1]-b,part)

        border = [(0,16),(11,16),(13,16.1),(15,16.5),(32,19.5),
                  (45,21.8),(46.5,21.98),(48,22)]
        for i,ref in enumerate((-Y,Y,-X,X)):
            for profile,direction in [([(0,8),(0,16)],ref),(border,Z)]:
                p = np.array([ring(d,z,i,ns,nt) for d,z in profile])
                surface(p,part,direction)

    def door(s,angle):
        start = len(m.p)
        a,c = sorted([s*1.65,s*550])
        l,r = a+85,c-85

        # Stiles and lower rails.
        for x in (a,r):
            box((x,385,2),(x+85,1977,26),fine=2)
        for y in (385,848):
            box((l,y,2),(r,y+85,26),0,1,fine=2)

        # The top rail follows the same arch as the upper field.
        rail = len(m.p)
        box((l,1851,2),(r,1977,26),0,1,fine=2)

        def bow(p):
            x,y,z = p.T
            return p+(41*(1-((2*x-l-r)/(r-l))**2)*(1977-y)/126)[:,None]*Y

        deform(rail,bow)
        panel(l,r,470,848,0)
        panel(l,r,933,1851,41)

        if s>0:
            box((.2,386,25),(21,1976,32),r=3,fine=2)
            tube([[10.6,t,31] for t in line(387,1975,24)],6,'paint',X,20)
            turn((52,1115,25),[(0,0),(16,0),(17,2),(16,4),(11,5),(8,8),
                 (7,13),(9,17),(14,20),(16,24),(16,28),(14,32),(10,35),
                 (5,36),(0,36)],'brass',Z,36)
        else:
            lock()

        # Moving hinge leaves and screw heads.
        for y in (607,1754):
            box((min(s*514,s*551),y-23,24),
                (max(s*514,s*551),y+23,27),1,0,'iron',1)
            for dy in (-13,13):
                turn((s*524,y+dy,26),[(0,0),(3,0),(3,1),(2,2),(0,2.3)],
                     'iron',Z,12)

        def hang(p):
            x,y,z = p.T
            f = 1-(x-s*551)**2/550**2
            return (p+(.72*np.sin((y-385)*pi/1592)*f)[:,None]*Z+
                    (s*(y-1181)*.00036)[:,None]*X-
                    ((551-s*x)*(.0014 if s<0 else .0008))[:,None]*Y)

        deform(start,hang)

        # Turn the complete leaf about its forward, outboard hinge pin.
        co,si = np.cos(np.deg2rad(angle)),s*np.sin(np.deg2rad(angle))
        rot = np.array([[co,0,si],[0,1,0],[-si,0,co]])
        pivot = np.array([s*551,0,32])
        for k in range(start,len(m.p)):
            m.p[k] = (m.p[k]-pivot)@rot.T+pivot
            m.n[k] = m.n[k]@rot.T

        # Fixed leaves and articulated barrels.
        for y in (607,1754):
            box((min(s*551,s*556),y-20,-6),
                (max(s*551,s*556),y+20,30),1,2,'iron',1)
            turn((s*551,y,32),[(0,-32),(3,-31),(4,-29),(3,-26),(5,-25),
                 (5,-9),(4.4,-8),(5,-7),(5,7),(4.4,8),(5,9),(5,25),
                 (3,26),(4,29),(3,31),(0,32)],'iron',Y,20)

    def lock():
        x,y = -46,1115
        start = len(m.p)

        # Shaped shield, rolled rim and dark keyway.
        part = ident('brass')
        wh = curve([(1,-46),(7,-42),(9,-37),(7,-31),(12,-25),(14,-18),
                    (11,-9),(16,1),(16,10),(10,19),(7,26),(11,33),
                    (8,39),(1,45)],65)
        w,h = wh.T
        dx = np.stack([-w,-w,-w+.6,w-.6,w,w],1)
        p = (np.array([x,y,25.95])+dx[...,None]*X+h[:,None,None]*Y+
             np.array([0,1,1.5,1.5,1,0])[:,None]*Z)
        n = unit(np.cross(np.gradient(p,axis=1),np.gradient(p,axis=0)))
        grid(p,n,(dx/w[:,None]+1)/2,h[:,None],part)

        for k,sg in [(0,-1),(-1,1)]:
            q = np.array([p[k,1:5],p[k,1:5].copy()])
            q[1,:,2] = 25.95
            grid(q,np.broadcast_to(sg*Y,q.shape),
                 (q[...,0]-x+16)/32,q[...,1],part)

        for dy in (-36,34):
            turn((x,y+dy,27),[(0,0),(2.4,0),(2.4,1),(1,2),(0,2)],
                 'brass',Z,12)

        box((x-2.7,y-14,27),(x+2.7,y,27.8),1,0,'dark',.3)
        turn((x,y,27),[(0,0),(5,0),(5,1),(0,1)],'dark',Z)
        deform(start,lambda p:p+.045*((p[:,1:2]-y)*X-(p[:,0:1]-x)*Y))

        # Key stem and pierced bow.
        turn((x,y,26),[(0,0),(3,0),(3,24),(5,25),(5,27),(3.5,29),
             (5,31),(4,33),(3,35),(0,35)],'brass',Z,18)
        t = np.linspace(0,2*pi,45)
        tube(np.stack([x+12*np.sin(t),y+2*np.sin(t),74-15*np.cos(t)],1),
             2,'brass',Y,12,False)

        # Cord loop and bound tassel.
        tube(curve([(x-11,y-3,77),(x-12,y+2,73),(x-13,y-2,70),
                    (x-10,y-22,71),(x-7,y-37,72),(x-8,y-40,75),
                    (x-11,y-24,78),(x-11,y-3,77)],48),1.25,'dark',X)
        turn((x-8,y-46,74),[(0,0),(5,0),(6,3),(5,7),(3,10),(0,11)],
             'brass',Y,18)
        for i in range(16):
            a = i*pi/8
            t = np.linspace(0,1,10)[:,None]
            path = (np.array([x-8,y-44,74])-t*rng.uniform(36,45)*Y+
                    (3+7*t**1.4)*(np.sin(a)*X+np.cos(a)*Z)+3*t*t*X)
            tube(path,1.65,'dark',X,6)

    def carving():
        # Fluted petals and two curling acanthus leaves.
        for s in (-1,1):
            t = np.linspace(0,1,56)[:,None]
            v = np.linspace(-1,1,17)
            w = (1+12*np.sin(pi*t)**.85)*(1+.12*np.sin(7*pi*t))
            xx = 21+103*t+v*w*.36
            yy = -5+14*np.sin(2*pi*t-.7)+15*t+v*w
            zz = -.5+(1-v*v)**.65*np.sin(pi*t)**.45*(
                4+2*np.exp(-35*v*v)+.8*np.cos(23*t-4*np.abs(v)))
            p = s*xx[...,None]*X+(2035+yy[...,None])*Y+zz[...,None]*Z
            grid(p,s*unit(np.cross(np.gradient(p,axis=0),
                                   np.gradient(p,axis=1))),
                 (v+1)/2,103*t,ident('paint'))

        turn((0,2035,-1),[(0,0),(31,0),(32,2),(31,4),(29,5),(27,3),
                          (22,3),(12,4),(0,4)],'paint',Z,56)

        for a in np.arange(10)*pi/5:
            t = np.linspace(0,1,16)[:,None]
            v = np.linspace(-1,1,11)
            w = 6*np.sin(pi*t)**.6+.1
            p = (2035*Y+(5+22*t[...,None])*(np.cos(a)*X+np.sin(a)*Y)+
                 (v*w)[...,None]*(-np.sin(a)*X+np.cos(a)*Y)+
                 (1+6*np.sin(pi*t)*(1-v*v)**.65)[...,None]*Z)
            grid(p,unit(np.cross(np.gradient(p,axis=0),
                                 np.gradient(p,axis=1))),
                 (v+1)/2,22*t,ident('paint'))

        turn((0,2035,1),[(0,0),(9,0),(9,3),(7,5),(4,6.5),(0,7)],
             'paint',Z)

    carving()
    door(-1,left)
    door(1,right)

    # Slow, continuous departures from straightness preserve the joints.
    def age(p):
        x,y,z = p.T
        return (p+(.64*np.sin(y*.007+.2)+.25*np.sin(z*.015))[:,None]*X+
                (.58*np.sin(.009*x+.4)*np.clip(y/90,0,1))[:,None]*Y+
                (.68*np.sin(.005*y+.003*x)+.32*np.sin(.013*x))[:,None]*Z)

    deform(0,age)

    for p,uv in zip(m.p,m.uv):
        p *= .001
        uv[:,1] *= .001

    return m


if __name__ == '__main__':
    for angle in (0,35):
        ids = iter(range(10000))
        mesh = wardrobe(lambda mat: next(ids),left=0,right=angle)
        p,n,uv,t = map(np.concatenate,(mesh.p,mesh.n,mesh.uv,mesh.t))

        print("right =",angle,"degrees")
        print("triangles =",len(t),"vertices =",len(p))
        print("bounds =",p.min(0),p.max(0))

        assert all(np.isfinite(q).all() for q in (p,n,uv))
        assert len(p)==len(n)==len(uv)==mesh.count
        assert t.min()>=0 and t.max()<len(p)
        assert len(np.concatenate(mesh.id))==len(t)
        assert 150000 <= len(t) <= 350000
        assert np.allclose(np.linalg.norm(n,axis=1),1,atol=1e-6)

        f = np.cross(p[t[:,1]]-p[t[:,0]],p[t[:,2]]-p[t[:,0]])
        assert (np.sum(f*n[t].mean(1),axis=1)>0).all()
