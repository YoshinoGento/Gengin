"""Bake signed planting margins in world metres, independently of the instance grid."""
import math
import farm_pier_path as trail
import farm_tour_land as tour


def capsule(x,z,ax,az,dx,dz,radius):
    t=max(0,min(1,((x-ax)*dx+(z-az)*dz)/(dx*dx+dz*dz)))
    return math.hypot(x-ax-t*dx,z-az-t*dz)-radius


def box(x,z,bounds):
    left,right,bottom,top=bounds
    dx,dz=max(left-x,x-right),max(bottom-z,z-top)
    return math.hypot(max(0,dx),max(0,dz))+min(0,max(dx,dz))


def margin_sampler(rows,keepouts):
    lines=[(*seg,trail.CLEAR_HALF) for seg in trail.segments()]
    for (_,a),(_,b) in zip(rows,rows[1:]):
        p,q=a[2],b[2]
        width=max(math.dist(edge,center) for row,center in ((a,p),(b,q)) for edge in (row[0],row[-1]))
        lines.append((p[0],p[2],q[0]-p[0],q[2]-p[2],width+.30))
    cx,cz,rx,rz=tour.POND
    rx,rz=rx+.6,rz+.6
    def margin(x,z):
        outer=min(33+3.4*math.sin(z*.19)+2.1*math.sin(z*.41)-abs(x),
                  z+17-3.6*math.sin(x*.13),49+3.8*math.cos(x*.22)-z)
        clearance=min(outer,(math.hypot((x-cx)/rx,(z-cz)/rz)-1)*min(rx,rz),
                      *(abs(x-tour.road_x(r,z))*.97-1.08 for r in range(2)),
                      *(box(x,z,b) for b in keepouts),
                      *(capsule(x,z,*seg) for seg in lines))
        # Leave swept blade clearance; broad lobes retreat inland, never towards the water.
        inset=2.05+.55*math.sin(.62*x+.29*z)+.38*math.sin(.34*x-.83*z)+.18*math.sin(1.5*x+.71*z)
        return round(max(-5,min(5,clearance-inset)),4)
    return margin
