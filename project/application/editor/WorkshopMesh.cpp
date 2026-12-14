#include "editor/WorkshopMesh.h"
#include <assimp/Importer.hpp>
#include <assimp/scene.h>
#include <assimp/postprocess.h>
#include <algorithm>
#include <cmath>
#include <fstream>
#include <limits>
#include <stdexcept>

namespace editor::assets {
namespace fs=std::filesystem;
std::string Utf8(const fs::path& p){
    auto s=p.generic_u8string();return {reinterpret_cast<const char*>(s.data()),s.size()};
}
Catalog Scan(const fs::path& root){
    Catalog out;std::error_code ec;
    fs::recursive_directory_iterator it(root,fs::directory_options::skip_permission_denied,ec),end;
    for(;!ec && it!=end;it.increment(ec)){
        const auto st=it->symlink_status(ec);if(ec)break;
        if(!fs::is_regular_file(st))continue;
        auto ext=it->path().extension().wstring();
        if(ext.size()!=4 || _wcsicmp(ext.c_str(),L".obj")!=0)continue;
        if(out.paths.size()>=4096){out.issue="先頭の4096件まで表示します。";break;}
        out.paths.push_back(it->path().lexically_relative(root));
    }
    if(ec)out.issue="素材フォルダーをすべて読み取れません。";
    std::sort(out.paths.begin(),out.paths.end());return out;
}
Mesh Import(const fs::path& path){
    constexpr size_t maxBytes=16*1024*1024,maxFaces=250000,maxVertices=750000;
    std::error_code ec;const auto bytes=fs::file_size(path,ec);
    if(ec || !bytes || bytes>maxBytes)throw std::runtime_error("OBJを読めません（上限16 MiB）。");
    std::string data(static_cast<size_t>(bytes),'\0');
    if(!std::ifstream(path,std::ios::binary).read(data.data(),static_cast<std::streamsize>(bytes)))
        throw std::runtime_error("OBJの読み込みに失敗しました。");
    Assimp::Importer importer;
    const auto* scene=importer.ReadFileFromMemory(data.data(),data.size(),aiProcess_Triangulate|aiProcess_JoinIdenticalVertices,"obj");
    if(!scene || !scene->HasMeshes())throw std::runtime_error("三角形のメッシュがありません。");
    Mesh out;out.bytes=bytes;
    const float inf=std::numeric_limits<float>::infinity();
    Point lo{inf,inf,inf},hi{-inf,-inf,-inf};
    for(unsigned m=0;m<scene->mNumMeshes;++m){
        const auto* mesh=scene->mMeshes[m];
        if(!mesh || !mesh->HasPositions() || !mesh->HasFaces())continue;
        if(mesh->mNumVertices>maxVertices-out.vertices.size() || mesh->mNumFaces>maxFaces-out.faces.size())
            throw std::runtime_error("表示上限（25万面／75万頂点）を超えています。");
        unsigned base=static_cast<unsigned>(out.vertices.size());++out.parts;
        for(unsigned i=0;i<mesh->mNumVertices;++i){
            const auto& p=mesh->mVertices[i];
            if(!std::isfinite(p.x)||!std::isfinite(p.y)||!std::isfinite(p.z) ||
               std::max({std::abs(p.x),std::abs(p.y),std::abs(p.z)})>1e15f)throw std::runtime_error("頂点座標が範囲外です。");
            lo={std::min(lo.x,p.x),std::min(lo.y,p.y),std::min(lo.z,p.z)};
            hi={std::max(hi.x,p.x),std::max(hi.y,p.y),std::max(hi.z,p.z)};
            out.vertices.push_back({p.x,p.y,p.z});
        }
        for(unsigned i=0;i<mesh->mNumFaces;++i){
            const auto& f=mesh->mFaces[i];if(f.mNumIndices!=3)continue;
            if(!f.mIndices || std::max({f.mIndices[0],f.mIndices[1],f.mIndices[2]})>=mesh->mNumVertices)
                throw std::runtime_error("面の頂点番号が不正です。");
            out.faces.push_back({base+f.mIndices[0],base+f.mIndices[1],base+f.mIndices[2]});
        }
    }
    if(out.faces.empty())throw std::runtime_error("表示できる面がありません。");
    out.extent={hi.x-lo.x,hi.y-lo.y,hi.z-lo.z};
    Point c{(hi.x+lo.x)*.5f,(hi.y+lo.y)*.5f,(hi.z+lo.z)*.5f};
    float radius=0;
    for(auto& v:out.vertices){v={v.x-c.x,v.y-c.y,v.z-c.z};radius=std::max(radius,std::hypot(v.x,v.y,v.z));}
    if(!(radius>0))throw std::runtime_error("モデルの大きさがゼロです。");
    for(auto& v:out.vertices){v.x/=radius;v.y/=radius;v.z/=radius;}
    return out;
}
std::vector<Run> Raster(const Mesh& mesh,const Orbit& orbit){
    constexpr int n=resolution;
    const float cy=std::cos(orbit.yaw),sy=std::sin(orbit.yaw),cp=std::cos(orbit.pitch),sp=std::sin(orbit.pitch);
    const float scale=n*.45f*std::clamp(orbit.zoom,.4f,3.f);
    std::vector<Point> points;points.reserve(mesh.vertices.size());
    for(const auto& v:mesh.vertices){
        const float z=sy*v.x+cy*v.z;
        points.push_back({n*.5f+scale*(cy*v.x-sy*v.z),n*.5f-scale*(cp*v.y-sp*z),scale*(sp*v.y+cp*z)});
    }
    std::vector<float> depth(n*n,-std::numeric_limits<float>::infinity());
    std::vector<unsigned char> color(n*n);
    size_t work=0;
    for(auto f:mesh.faces){
        const auto a=points[f[0]],b=points[f[1]],c=points[f[2]];
        const float ax=b.x-a.x,ay=b.y-a.y,az=b.z-a.z,bx=c.x-a.x,by=c.y-a.y,bz=c.z-a.z;
        const float area=ax*by-ay*bx;if(std::abs(area)<.0001f)continue;
        const int x0=std::max(0,int(std::floor(std::min({a.x,b.x,c.x})))),x1=std::min(n-1,int(std::ceil(std::max({a.x,b.x,c.x}))));
        const int y0=std::max(0,int(std::floor(std::min({a.y,b.y,c.y})))),y1=std::min(n-1,int(std::ceil(std::max({a.y,b.y,c.y}))));
        if(x1<x0 || y1<y0)continue;
        work+=size_t(x1-x0+1)*(y1-y0+1);
        if(work>32000000)throw std::runtime_error("面の重なりが多すぎます。縮小して確認してください。");
        const float nx=ay*bz-az*by,ny=az*bx-ax*bz;
        const float light=std::clamp((-.38f*nx-.55f*ny+.74f*area)*std::copysign(1.f,area)/std::hypot(nx,ny,area),0.f,1.f);
        const auto tone=static_cast<unsigned char>(4+int(20*light));
        const float edgeA=std::hypot(bx-ax,by-ay)/std::abs(area),edgeB=std::hypot(bx,by)/std::abs(area),edgeC=std::hypot(ax,ay)/std::abs(area);
        for(int y=y0;y<=y1;++y)for(int x=x0;x<=x1;++x){
            const float dx=x+.5f-a.x,dy=y+.5f-a.y;
            const float u=(dx*by-dy*bx)/area,v=(ax*dy-ay*dx)/area,w=1-u-v;
            if(std::min({u,v,w})<0)continue;
            const float z=a.z+az*u+bz*v;const int k=y*n+x;
            if(z<=depth[k])continue;
            depth[k]=z;color[k]=orbit.edges && (w<edgeA*.75f || u<edgeB*.75f || v<edgeC*.75f)?1:tone;
        }
    }
    std::vector<Run> runs;
    for(int y=0;y<n;++y)for(int x=0;x<n;){
        int end=x+1;auto t=color[y*n+x];while(end<n && color[y*n+end]==t)++end;
        if(t)runs.push_back({uint16_t(x),uint16_t(y),uint16_t(end-x),t});x=end;
    }
    return runs;
}
}
