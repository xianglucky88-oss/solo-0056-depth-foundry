#include "foundry.h"
#include <math.h>
#include <stdlib.h>
#include <string.h>

/*
 * 测地线采用 Crane, Weischedel, Wardetzky (2013) 的 heat method：
 *   1. 在源点注入热，求解短时热扩散 (M - t L) u（本文件 L 为负半定余切拉普拉斯）
 *   2. 取 X = -grad u / |grad u|
 *   3. 求解 Poisson L phi = -div X，phi 即到源点的测地距离
 * 离散算子只通过共享索引顶点的邻接建立：坐标重合但索引不同的接缝不会被跨越。
 *
 * 路径追踪：先在起点面内沿 -grad phi 走到第一个网格顶点，之后在顶点邻接图上
 * 做严格最陡下降（每步走到 phi 最小的相邻顶点），进入终点所在面后直线收尾。
 * 顶点图下降确定、无横跳、不受退化三角形影响，并天然尊重接缝与开口。
 */

typedef struct { size_t n, nnz; size_t *row_ptr; size_t *col; double *val; } CSR;
typedef struct { Vec v[3]; double area; double cot[3]; } FaceGeom;

static double vdist(Vec a,Vec b) {
    double dx=a.x-b.x, dy=a.y-b.y, dz=a.z-b.z;
    return sqrt(dx*dx+dy*dy+dz*dz);
}

static FaceGeom *build_geom(const Mesh *mesh) {
    FaceGeom *geom=malloc(mesh->count*sizeof(*geom));
    if (!geom) return NULL;
    for (size_t f=0;f<mesh->count;f++) {
        for (int k=0;k<3;k++) geom[f].v[k]=mesh->faces[f].v[k];
        Vec a=geom[f].v[0], b=geom[f].v[1], c=geom[f].v[2];
        Vec ab=subtract(b,a), ac=subtract(c,a);
        geom[f].area=.5*length3(cross(ab,ac));
        if (geom[f].area<1e-20) geom[f].area=1e-20;
        for (int k=0;k<3;k++) {
            Vec p=geom[f].v[k];
            Vec eq=subtract(geom[f].v[(k+1)%3],p), er=subtract(geom[f].v[(k+2)%3],p);
            double cl=length3(cross(eq,er));
            geom[f].cot[k]=cl>1e-20 ? dot(eq,er)/cl : 0;
        }
    }
    return geom;
}

static void csr_free(CSR *m) { free(m->row_ptr); free(m->col); free(m->val); *m=(CSR){0}; }

static bool build_matrices(const Mesh *mesh,const FaceGeom *geom,CSR *lap,CSR *heat) {
    size_t n=mesh->vcount;
    lap->n=heat->n=n;
    lap->row_ptr=malloc((n+1)*sizeof(size_t));
    heat->row_ptr=malloc((n+1)*sizeof(size_t));
    size_t *degree=calloc(n,sizeof(size_t));
    if (!lap->row_ptr||!heat->row_ptr||!degree) { free(degree); return false; }
    for (size_t e=0;e<mesh->edge_count;e++) {
        degree[mesh->edge_verts[e*2]]++;
        degree[mesh->edge_verts[e*2+1]]++;
    }
    lap->row_ptr[0]=heat->row_ptr[0]=0;
    for (size_t v=0;v<n;v++) {
        lap->row_ptr[v+1]=lap->row_ptr[v]+degree[v]+1;
        heat->row_ptr[v+1]=heat->row_ptr[v]+degree[v]+1;
    }
    size_t nnz=lap->row_ptr[n];
    lap->nnz=heat->nnz=nnz;
    lap->col=malloc(nnz*sizeof(size_t)); heat->col=malloc(nnz*sizeof(size_t));
    lap->val=calloc(nnz,sizeof(double)); heat->val=calloc(nnz,sizeof(double));
    size_t *fill=calloc(n,sizeof(size_t));
    if (!lap->col||!heat->col||!lap->val||!heat->val||!fill) { free(degree);free(fill); return false; }
    for (size_t e=0;e<mesh->edge_count;e++) {
        size_t a=mesh->edge_verts[e*2], b=mesh->edge_verts[e*2+1];
        lap->col[lap->row_ptr[a]+fill[a]++]=b;
        lap->col[lap->row_ptr[b]+fill[b]++]=a;
    }
    for (size_t v=0;v<n;v++) lap->col[lap->row_ptr[v]+fill[v]++]=v;
    for (size_t v=0;v<n;v++) {
        size_t lo=lap->row_ptr[v], hi=lap->row_ptr[v+1];
        for (size_t i=lo+1;i<hi;i++) {
            size_t key=lap->col[i], j=i;
            while (j>lo && lap->col[j-1]>key) { lap->col[j]=lap->col[j-1]; j--; }
            lap->col[j]=key;
        }
    }
    memcpy(heat->col,lap->col,nnz*sizeof(size_t));
    for (size_t f=0;f<mesh->count;f++) {
        size_t iv[3]={mesh->index[f*3],mesh->index[f*3+1],mesh->index[f*3+2]};
        for (int k=0;k<3;k++) {
            double w=.5*geom[f].cot[k];
            size_t a=iv[(k+1)%3], b=iv[(k+2)%3];
            for (size_t i=lap->row_ptr[a];i<lap->row_ptr[a+1];i++) if (lap->col[i]==b) { lap->val[i]+=w; break; }
            for (size_t i=lap->row_ptr[b];i<lap->row_ptr[b+1];i++) if (lap->col[i]==a) { lap->val[i]+=w; break; }
        }
    }
    for (size_t v=0;v<n;v++) {
        double sum=0;
        for (size_t i=lap->row_ptr[v];i<lap->row_ptr[v+1];i++)
            if (lap->col[i]!=v) sum+=lap->val[i];
        for (size_t i=lap->row_ptr[v];i<lap->row_ptr[v+1];i++)
            if (lap->col[i]==v) lap->val[i]=-sum;
    }
    double *mass=calloc(n,sizeof(double));
    if (!mass) { free(degree); free(fill); return false; }
    for (size_t f=0;f<mesh->count;f++) {
        double third=geom[f].area/3;
        for (int k=0;k<3;k++) mass[mesh->index[f*3+k]]+=third;
    }
    for (size_t v=0;v<n;v++) {
        if (mass[v]<1e-20) mass[v]=1e-20;
        for (size_t i=heat->row_ptr[v];i<heat->row_ptr[v+1];i++)
            heat->val[i]=heat->col[i]==v ? mass[v] : 0;
    }
    free(mass); free(degree); free(fill);
    return true;
}

static void mat_vec(const CSR *m,const double *x,double *r) {
    for (size_t v=0;v<m->n;v++) {
        double acc=0;
        for (size_t i=m->row_ptr[v];i<m->row_ptr[v+1];i++) acc+=m->val[i]*x[m->col[i]];
        r[v]=acc;
    }
}

/* Jacobi 预条件共轭梯度；fixed 行的解被钉住，用于消除 Poisson 的零空间 */
static bool solve_cg(const CSR *m,const double *rhs,const size_t *fixed,size_t fixed_count,
                     double diag_floor,double tol,double *x) {
    size_t n=m->n;
    double *r=malloc(n*sizeof(double)), *z=malloc(n*sizeof(double));
    double *p=malloc(n*sizeof(double)), *tmp=malloc(n*sizeof(double));
    double *inv_diag=malloc(n*sizeof(double));
    if (!r||!z||!p||!tmp||!inv_diag) { free(r);free(z);free(p);free(tmp);free(inv_diag); return false; }
    for (size_t v=0;v<n;v++) {
        inv_diag[v]=1/diag_floor;
        for (size_t i=m->row_ptr[v];i<m->row_ptr[v+1];i++)
            if (m->col[i]==v) inv_diag[v]=1/fmax(fabs(m->val[i]),diag_floor);
        x[v]=0;
    }
    for (size_t i=0;i<fixed_count;i++) x[fixed[i]]=rhs[fixed[i]];
    mat_vec(m,x,tmp);
    double bnorm2=0;
    for (size_t v=0;v<n;v++) { r[v]=rhs[v]-tmp[v]; bnorm2+=r[v]*r[v]; }
    for (size_t i=0;i<fixed_count;i++) r[fixed[i]]=0;
    if (bnorm2<1e-30) { free(r);free(z);free(p);free(tmp);free(inv_diag); return true; }
    for (size_t v=0;v<n;v++) z[v]=inv_diag[v]*r[v];
    memcpy(p,z,n*sizeof(double));
    double rz=0;
    for (size_t v=0;v<n;v++) rz+=r[v]*z[v];
    for (size_t it=0;it<n*3+64;it++) {
        mat_vec(m,p,tmp);
        for (size_t i=0;i<fixed_count;i++) tmp[fixed[i]]=0;
        double denom=0;
        for (size_t v=0;v<n;v++) denom+=p[v]*tmp[v];
        if (fabs(denom)<1e-30) break;
        double alpha=rz/denom;
        for (size_t v=0;v<n;v++) { x[v]+=alpha*p[v]; r[v]-=alpha*tmp[v]; }
        for (size_t i=0;i<fixed_count;i++) r[fixed[i]]=0;
        double rr=0;
        for (size_t v=0;v<n;v++) rr+=r[v]*r[v];
        if (sqrt(rr/bnorm2)<tol) break;
        for (size_t v=0;v<n;v++) z[v]=inv_diag[v]*r[v];
        double rz_new=0;
        for (size_t v=0;v<n;v++) rz_new+=r[v]*z[v];
        double beta=rz_new/rz;
        for (size_t v=0;v<n;v++) p[v]=z[v]+beta*p[v];
        rz=rz_new;
    }
    free(r);free(z);free(p);free(tmp);free(inv_diag);
    return true;
}

/* grad u = 1/(2A) sum_i u_i (N x (v_{i-1} - v_{i+1}))，面内常量 */
static Vec face_gradient(const FaceGeom *g,const double u[3]) {
    Vec nrm=unit(cross(subtract(g->v[1],g->v[0]),subtract(g->v[2],g->v[0])));
    Vec acc={0,0,0};
    for (int i=0;i<3;i++) {
        Vec edge=subtract(g->v[(i+2)%3],g->v[(i+1)%3]);
        acc=add(acc,scale(cross(nrm,edge),u[i]/(2*g->area)));
    }
    return acc;
}

typedef struct { Vec *items; size_t count, cap; } VecList;

static bool list_push(VecList *list,Vec v) {
    if (list->count==list->cap) {
        size_t next=list->cap?list->cap*2:32;
        Vec *grown=realloc(list->items,next*sizeof(*grown));
        if (!grown) return false;
        list->items=grown; list->cap=next;
    }
    list->items[list->count++]=v;
    return true;
}

/* 顶点->邻接面环（扁平存储，ring[v] 指向 flat 中段） */
static size_t **build_vertex_faces(const Mesh *mesh,size_t **offset_out) {
    size_t n=mesh->vcount;
    size_t *degree=calloc(n,sizeof(size_t));
    size_t *offset=malloc((n+1)*sizeof(size_t));
    if (!degree||!offset) { free(degree);free(offset); return NULL; }
    for (size_t f=0;f<mesh->count;f++)
        for (int k=0;k<3;k++) degree[mesh->index[f*3+k]]++;
    offset[0]=0;
    for (size_t v=0;v<n;v++) offset[v+1]=offset[v]+degree[v];
    size_t **ring=malloc(n*sizeof(*ring));
    size_t *flat=malloc(offset[n]*sizeof(size_t));
    size_t *cursor=calloc(n,sizeof(size_t));
    if (!ring||!flat||!cursor) { free(degree);free(offset);free(ring);free(flat);free(cursor); return NULL; }
    for (size_t v=0;v<n;v++) ring[v]=flat+offset[v];
    for (size_t f=0;f<mesh->count;f++)
        for (int k=0;k<3;k++) ring[mesh->index[f*3+k]][cursor[mesh->index[f*3+k]]++]=f;
    free(degree);free(cursor);
    *offset_out=offset;
    return ring;
}

static void bary_weights(const FaceGeom *geom,size_t face,Vec p,float w[3]) {
    Vec a=geom[face].v[0],b=geom[face].v[1],c=geom[face].v[2];
    Vec v0=subtract(b,a),v1=subtract(c,a),v2=subtract(p,a);
    float d00=(float)dot(v0,v0), d01=(float)dot(v0,v1), d11=(float)dot(v1,v1);
    float d20=(float)dot(v2,v0), d21=(float)dot(v2,v1);
    float denom=fmaxf(d00*d11-d01*d01,1e-20f);
    w[1]=(d11*d20-d01*d21)/denom;
    w[2]=(d00*d21-d01*d20)/denom;
    w[0]=1-w[1]-w[2];
    for (int k=0;k<3;k++) w[k]=fmaxf(0,fminf(1,w[k]));
}

static double interpolate_phi(const Mesh *mesh,const double *phi,size_t face,const float *w) {
    double acc=0;
    for (int k=0;k<3;k++) acc+=w[k]*phi[mesh->index[face*3+k]];
    return acc;
}

/* 求源点（face 内、重心坐标 source_w）到各顶点的测地距离 phi */
static double *heat_solve(const Mesh *mesh,size_t source_face,const float source_w[3],
                          const FaceGeom *geom,const CSR *lap,const CSR *heat) {
    size_t n=mesh->vcount;
    double *rhs=calloc(n,sizeof(double));
    double *u=malloc(n*sizeof(double));
    double *phi=malloc(n*sizeof(double));
    double *div=calloc(n,sizeof(double));
    CSR solver;
    if (!rhs||!u||!phi||!div) { free(rhs);free(u);free(phi);free(div); return NULL; }
    double h=0;
    for (size_t e=0;e<mesh->edge_count;e++)
        h+=vdist(mesh->verts[mesh->edge_verts[e*2]],mesh->verts[mesh->edge_verts[e*2+1]]);
    h=mesh->edge_count ? h/(double)mesh->edge_count : 1;
    double t=h*h;
    /* A = M + t L_paper = M - t*L（本文件 L 为负半定） */
    solver=*heat;
    solver.val=malloc(heat->nnz*sizeof(double));
    if (!solver.val) { free(rhs);free(u);free(phi);free(div); return NULL; }
    for (size_t i=0;i<heat->nnz;i++) solver.val[i]=heat->val[i]-t*lap->val[i];
    size_t iv0[3]={mesh->index[source_face*3],mesh->index[source_face*3+1],mesh->index[source_face*3+2]};
    for (int k=0;k<3;k++) rhs[iv0[k]]=source_w[k];
    if (!solve_cg(&solver,rhs,NULL,0,1e-12,1e-10,u)) { free(solver.val);free(rhs);free(u);free(phi);free(div); return NULL; }
    free(solver.val);
    /* 积分散度（论文顶点 i 的面贡献）：
       1/2 [ cot a_{i+1} (v_i-v_{i+1}).X + cot a_{i-1} (v_i-v_{i-1}).X ] */
    for (size_t f=0;f<mesh->count;f++) {
        size_t iv[3]={mesh->index[f*3],mesh->index[f*3+1],mesh->index[f*3+2]};
        double fu[3]={u[iv[0]],u[iv[1]],u[iv[2]]};
        Vec grad=face_gradient(&geom[f],fu);
        float gl=length3(grad);
        if (gl<1e-20f) continue;
        Vec x=scale(grad,-1/gl);
        for (int i=0;i<3;i++) {
            Vec ep=subtract(geom[f].v[i],geom[f].v[(i+1)%3]);
            Vec em=subtract(geom[f].v[i],geom[f].v[(i+2)%3]);
            double d=.5*(geom[f].cot[(i+1)%3]*dot(ep,x)+geom[f].cot[(i+2)%3]*dot(em,x));
            div[iv[i]]+=d;
        }
    }
    /* 拉普拉斯系统奇异（常数零空间）：右端先按 L=-L_paper 约定取负，再去均值，
     * 并钉住一个顶点为 0 得到最小范数解；最后平移使源点距离为零 */
    for (size_t v=0;v<n;v++) div[v]=-div[v];
    double mean=0;
    for (size_t v=0;v<n;v++) mean+=div[v];
    mean/= (double)n;
    for (size_t v=0;v<n;v++) div[v]-=mean;
    size_t pinned=iv0[0];
    div[pinned]=0;
    if (!solve_cg(lap,div,&pinned,1,1e-12,1e-10,phi)) { free(rhs);free(u);free(phi);free(div); return NULL; }
    double src_phi=interpolate_phi(mesh,phi,source_face,source_w);
    for (size_t v=0;v<n;v++) phi[v]-=src_phi;
    free(rhs);free(u);free(div);
    return phi;
}

/*
 * 边链法追踪（Mitchell–Mount–Papadimitriou 风格的离散实现）。
 * 状态始终是“某个面内的一个点”，沿该面的常量 -grad phi 直线走到一条边：
 *   - 击中边内部：跨到共享该边的邻面，继续；
 *   - 击中边端点（网格顶点）：在以该顶点为端点的所有边中，选 phi 严格下降
 *     且最贴合下降方向的一条，走到其另一端，再进入对应邻面。
 * 全程用“严格下降 + 已访问顶点去重”保证终止；不做面/顶点模式切换，
 * 因而不会在对称邻面间横跳。接缝因半边 opposite 为 -1 而无法穿越。
 */

/* 在面 face 内从 p 沿 dir 求首个出口。p 落在顶点上时（from_vertex）放行 t≈0，
 * 使射线能离开该顶点。is_vertex 为真时出口是边端点，vertex_corner 给端点角号。 */
static int face_exit(const FaceGeom *geom,size_t face,Vec p,Vec dir,bool from_vertex,
                     Vec *hit,bool *is_vertex,int *vertex_corner) {
    float t_min=from_vertex ? -1e-7f : 1e-9f;
    float best_t=INFINITY; int best_edge=-1; float best_s=0;
    for (int k=0;k<3;k++) {
        Vec a=geom[face].v[k], b=geom[face].v[(k+1)%3], e=subtract(b,a);
        Vec n=cross(e,dir); float nn=(float)dot(n,n);
        if (nn<1e-20f) continue;
        Vec ap=subtract(a,p);
        float tt=(float)dot(cross(ap,e),n)/nn;
        float ss=(float)dot(cross(ap,dir),n)/nn;
        if (tt>t_min && ss>=-1e-6f && ss<=1+1e-6f && tt<best_t) {
            best_t=tt; best_edge=k; best_s=ss;
        }
    }
    /* 退化回退：方向与边近似平行时，选朝前进方向投影最大的边，夹紧到其端点 */
    if (best_edge<0) {
        float best_proj=-1e30f;
        for (int k=0;k<3;k++) {
            Vec a=geom[face].v[k], b=geom[face].v[(k+1)%3];
            Vec mid=scale(add(a,b),.5f);
            float proj=dot(dir,unit(subtract(mid,p)));
            if (proj>best_proj) { best_proj=proj; best_edge=k; }
        }
        if (best_edge<0) return -1;
        Vec a=geom[face].v[best_edge], b=geom[face].v[(best_edge+1)%3];
        Vec pa=subtract(a,p), pb=subtract(b,p);
        if (dot(pa,dir)>=dot(pb,dir)) { *hit=a; best_s=0; }
        else { *hit=b; best_s=1; }
        *is_vertex=true; *vertex_corner=best_s==0?best_edge:(best_edge+1)%3;
        return best_edge;
    }
    if (best_t<0) best_t=0;
    *hit=add(p,scale(dir,best_t));
    if (from_vertex && best_t<=1e-7f) {
        /* 从顶点出发却走不出去：出口就是该顶点本身，交由顶点续接换面 */
        *is_vertex=true;
        *vertex_corner = best_s<=1e-5f ? best_edge
                       : best_s>=1-1e-5f ? (best_edge+1)%3
                       : best_edge;
        return best_edge;
    }
    if (from_vertex) { *is_vertex=false; return best_edge; } /* 已离开起点顶点 */
    /* 顶点判定用交点到边端点的实际距离（相对边长），避免细长三角形上
     * 归一化参数 s 的绝对阈值误把边内点当成顶点 */
    Vec ea=geom[face].v[best_edge], eb=geom[face].v[(best_edge+1)%3];
    float elen=length3(subtract(eb,ea));
    float da=length3(subtract(*hit,ea)), db=length3(subtract(*hit,eb));
    float rel=1e-4f;
    if (da<=elen*rel) { *is_vertex=true; *vertex_corner=best_edge; }
    else if (db<=elen*rel) { *is_vertex=true; *vertex_corner=(best_edge+1)%3; }
    else *is_vertex=false;
    return best_edge;
}

/* 顶点处的连续下降方向：对周围各面的 -grad phi 按面积加权平均。
 * 这是热方法距离场在顶点邻域的最陡下降方向，比在离散面中择优更稳定。 */
static Vec averaged_descent(const Mesh *mesh,const FaceGeom *geom,const double *phi,
                            size_t vert,size_t **ring,const size_t *vf_offset) {
    Vec acc={0,0,0}; double wsum=0;
    size_t base=vf_offset[vert];
    for (size_t k=base;k<vf_offset[vert+1];k++) {
        size_t f=ring[vert][k-base];
        size_t fiv[3]={mesh->index[f*3],mesh->index[f*3+1],mesh->index[f*3+2]};
        double ffv[3]={phi[fiv[0]],phi[fiv[1]],phi[fiv[2]]};
        Vec fg=face_gradient(&geom[f],ffv);
        double w=geom[f].area;
        acc=add(acc,scale(fg,(float)w));
        wsum+=w;
    }
    if (wsum>0) acc=scale(acc,(float)(1/wsum));
    float l=length3(acc);
    return l>1e-18f ? scale(acc,-1/l) : (Vec){0,0,0};
}

/* 判断 p 是否在某顶点的小邻域内，返回顶点索引（否则 SIZE_MAX） */
static size_t near_vertex(const Mesh *mesh,size_t face,Vec p,float tol) {
    for (int k=0;k<3;k++) {
        size_t vi=mesh->index[face*3+k];
        if (length3(subtract(mesh->verts[vi],p))<=tol) return vi;
    }
    return SIZE_MAX;
}

/*
 * 精确最陡下降追踪：每一步都在当前面内沿 -grad phi 直线精确走到第一条出口边，
 * 再经半边表进入邻面，因此路径始终贴在表面上、不会像固定步长积分那样飘出三角形。
 * 命中网格顶点（或开口边界端点）时，用面积加权平均梯度作为连续下降方向，
 * 在以该顶点为公共顶点的邻面中选方向朝内的一张继续，保证跨顶点不横跳、
 * 跨不过未焊接的接缝（那里半边 opposite 为 -1）。进入终点面后直线收尾。
 */

/* 在顶点 vert 处选一张继续下降的邻面。评分结合两点：该面自身 -grad 与顶点
 * 平均下降方向的一致性，以及方向确实从顶点指向面内（与重心同向）。 */
static size_t continue_face_at_vertex(const Mesh *mesh,const FaceGeom *geom,const double *phi,
                                      size_t vert,size_t exclude,size_t **ring,
                                      const size_t *vf_offset,Vec *out_dir) {
    Vec avg=averaged_descent(mesh,geom,phi,vert,ring,vf_offset);
    if (length3(avg)<1e-18f) return SIZE_MAX;
    Vec vp=mesh->verts[vert];
    size_t choice=SIZE_MAX; float best=-1e30f;
    size_t loose=SIZE_MAX; float loose_best=-1e30f; /* 放宽 inward 后的候选 */
    for (size_t k=vf_offset[vert];k<vf_offset[vert+1];k++) {
        size_t f=ring[vert][k-vf_offset[vert]];
        if (f==exclude) continue;
        size_t fiv[3]={mesh->index[f*3],mesh->index[f*3+1],mesh->index[f*3+2]};
        double ffv[3]={phi[fiv[0]],phi[fiv[1]],phi[fiv[2]]};
        Vec fg=face_gradient(&geom[f],ffv);
        float fgl=length3(fg);
        if (fgl<1e-18f) continue;
        Vec fd=scale(fg,-1/fgl);
        Vec c=scale(add(add(geom[f].v[0],geom[f].v[1]),geom[f].v[2]),1/3.0f);
        float inward=dot(fd,unit(subtract(c,vp)));
        float consistency=dot(fd,avg);
        if (inward>1e-4f && consistency>best) { best=consistency; choice=f; }
        if (inward>-0.2f && consistency>loose_best) { loose_best=consistency; loose=f; }
    }
    if (choice==SIZE_MAX) choice=loose; /* 严格朝内无候选时放宽，避免在顶点卡死 */
    if (choice!=SIZE_MAX && out_dir) *out_dir=avg;
    return choice;
}

static bool trace_path(const Mesh *mesh,const FaceGeom *geom,const double *phi,
                       size_t start_face,Vec walk_start,
                       size_t end_face,Vec walk_end,
                       size_t **ring,const size_t *vf_offset,
                       VecList *path,bool *converged) {
    if (converged) *converged=false;
    if (!list_push(path,walk_start)) return false;
    float min_edge=INFINITY;
    for (size_t e=0;e<mesh->edge_count;e++) {
        float d=(float)vdist(mesh->verts[mesh->edge_verts[e*2]],mesh->verts[mesh->edge_verts[e*2+1]]);
        if (d<min_edge) min_edge=d;
    }
    size_t face=start_face;
    Vec p=walk_start;
    size_t *seen=calloc(mesh->vcount,sizeof(size_t));
    size_t seen_count=0;
    if (!seen) return false;
    bool finished=false;
    bool at_vertex=false;   /* p 是否正落在当前面的某个顶点上 */
    for (size_t step=0; step<mesh->count*12+1024; step++) {
        if (face==end_face) { list_push(path,walk_end); finished=true; if (converged) *converged=true; break; }
        /* 已贴近终点：同面或共享边的邻面内直接直线收尾，避免末端过冲折回 */
        if (step>0 && length3(subtract(p,walk_end))<=min_edge) {
            list_push(path,walk_end); finished=true; if (converged) *converged=true; break;
        }
        bool near_end_face=false;
        for (int k=0;k<3;k++) {
            int opp=mesh->opposite[face*3+k];
            if (opp>=0 && (size_t)opp/3==end_face) { near_end_face=true; break; }
        }
        if (step>0 && near_end_face) {
            list_push(path,walk_end); finished=true; if (converged) *converged=true; break;
        }
        size_t iv[3]={mesh->index[face*3],mesh->index[face*3+1],mesh->index[face*3+2]};
        /* 落在顶点上时用面积加权平均方向，保证跨顶点连续；否则用面常量梯度。
         * 起点（step 0）即使恰在顶点上也坚持用起点面梯度，避免被邻域平均带偏。 */
        size_t nv=SIZE_MAX;
        if (at_vertex && step>0) nv=near_vertex(mesh,face,p,min_edge*.05f);
        Vec raw;
        if (nv!=SIZE_MAX) raw=averaged_descent(mesh,geom,phi,nv,ring,vf_offset);
        else {
            double fv[3]={phi[iv[0]],phi[iv[1]],phi[iv[2]]};
            Vec g=face_gradient(&geom[face],fv);
            float gl=length3(g);
            if (gl<1e-18f) break;
            raw=scale(g,-1/gl);
        }
        Vec dir=raw;
        if (length3(dir)<1e-18f) break;
        Vec hit; bool is_vertex; int vcorner;
        int edge=face_exit(geom,face,p,dir,nv!=SIZE_MAX,&hit,&is_vertex,&vcorner);
        /* 面内点的下降射线恰好扎进顶点时，在面内对方向做小正交扰动，
         * 让它从顶点旁的边内部穿过；两个扰动方向中选取落点最接近终点的 */
        if (edge>=0 && is_vertex && nv==SIZE_MAX) {
            Vec fn=unit(cross(subtract(geom[face].v[1],geom[face].v[0]),
                              subtract(geom[face].v[2],geom[face].v[0])));
            Vec side=cross(fn,dir);
            if (length3(side)>1e-18f) {
                side=unit(side);
                Vec best_hit=hit; int best_edge=edge; bool found=false; float best_d=length3(subtract(hit,walk_end));
                for (int sgn=-1;sgn<=1;sgn+=2) {
                    Vec alt=unit(add(dir,scale(side,0.02f*sgn)));
                    Vec h2; bool iv2; int vc2;
                    int r=face_exit(geom,face,p,alt,false,&h2,&iv2,&vc2);
                    if (r>=0 && !iv2) {
                        float dd=length3(subtract(h2,walk_end));
                        if (!found || dd<best_d) { found=true; best_d=dd; best_hit=h2; best_edge=r; dir=alt; }
                    }
                }
                if (found) { hit=best_hit; edge=best_edge; is_vertex=false; }
            }
        }
        if (edge<0) break;
        at_vertex=false;
        if (is_vertex) {
            size_t vert=iv[vcorner];
            bool already=false;
            for (size_t i=0;i<seen_count;i++) if (seen[i]==vert) { already=true; break; }
            if (already) break;
            seen[seen_count++]=vert;
            if (length3(subtract(mesh->verts[vert],p))>1e-9f && !list_push(path,mesh->verts[vert])) break;
            p=mesh->verts[vert];
            size_t nf=continue_face_at_vertex(mesh,geom,phi,vert,face,ring,vf_offset,&dir);
            if (nf==SIZE_MAX) break;
            face=nf; at_vertex=true;
            continue;
        }
        /* 边内部出口 */
        int opposite=mesh->opposite[face*3+edge];
        if (!list_push(path,hit)) break;
        if (opposite<0) {
            /* 开口边界（含未焊接缝）：在该边两个端点中找一个能在同片内续接下降面的，
             * 优先 phi 较小者；都不能续接则沿边界边走到另一端贴边绕行。
             * 缝另一侧顶点索引不同，不会出现在端点邻接面环中，故无法跨缝。 */
            size_t cands[2]={iv[edge], iv[(edge+1)%3]};
            if (phi[cands[1]]<phi[cands[0]]) { size_t tmp=cands[0]; cands[0]=cands[1]; cands[1]=tmp; }
            size_t pick=SIZE_MAX, nf=SIZE_MAX;
            for (int ci=0;ci<2;ci++) {
                size_t cand=cands[ci];
                bool already=false;
                for (size_t i=0;i<seen_count;i++) if (seen[i]==cand) { already=true; break; }
                if (already) continue;
                size_t tf=continue_face_at_vertex(mesh,geom,phi,cand,face,ring,vf_offset,&dir);
                if (tf!=SIZE_MAX) { pick=cand; nf=tf; break; }
            }
            /* 无理想下降面时，退而选一个未访问端点的任意邻接面（排除当前面），
             * 保证贴着表面绕行而不是直线穿过边界/接缝 */
            if (pick==SIZE_MAX) {
                for (int ci=0;ci<2 && nf==SIZE_MAX;ci++) {
                    size_t cand=cands[ci];
                    bool already=false;
                    for (size_t i=0;i<seen_count;i++) if (seen[i]==cand) { already=true; break; }
                    if (already) continue;
                    for (size_t k=vf_offset[cand];k<vf_offset[cand+1];k++) {
                        size_t tf=ring[cand][k-vf_offset[cand]];
                        if (tf!=face) { pick=cand; nf=tf; break; }
                    }
                }
            }
            if (pick==SIZE_MAX) break; /* 两端均已访问：终止，由同片兜底处理 */
            if (seen_count>=mesh->vcount) break;
            seen[seen_count++]=pick;
            if (length3(subtract(mesh->verts[pick],p))>1e-9f && !list_push(path,mesh->verts[pick])) break;
            p=mesh->verts[pick];
            face=nf; at_vertex=true;
            continue;
        }
        p=hit;
        face=(size_t)opposite/3;
        /* 跨边落点若恰好是新面顶点，下一轮按顶点处理 */
        at_vertex = near_vertex(mesh,face,p,min_edge*.05f)!=SIZE_MAX;
    }
    free(seen);
    if (!finished) list_push(path,walk_end); /* 同连通片内直线收尾 */
    if (converged) *converged=finished;
    return true;
}

void measure_reset(Measurement *measure) {
    for (int i=0;i<2;i++) measure->points[i]=(MeasurePoint){0};
    free(measure->path);
    *measure=(Measurement){0};
}

bool measure_compute(Measurement *measure,const Scene *scene) {
    free(measure->path);
    measure->path=NULL; measure->path_count=0; measure->reachable=false; measure->length=0;
    MeasurePoint a=measure->points[0], b=measure->points[1];
    if (!a.set || !b.set || !a.owner || a.owner!=b.owner || a.owner>scene->count) return false;
    const Object *object=&scene->objects[a.owner-1];
    const Mesh *mesh=&object->mesh;
    if (!mesh->index || mesh->components==0) return false;
    if (a.face>=mesh->count || b.face>=mesh->count) return false;
    size_t ca=mesh->component[mesh->index[a.face*3]];
    size_t cb=mesh->component[mesh->index[b.face*3]];
    if (ca!=cb) return false;
    FaceGeom *geom=build_geom(mesh);
    CSR lap={0}, heat={0};
    size_t *vf_offset=NULL;
    size_t **ring=build_vertex_faces(mesh,&vf_offset);
    double *phi=NULL;
    VecList local={0};
    bool ok=geom && ring && build_matrices(mesh,geom,&lap,&heat);
    if (ok) {
        float wa[3], wb[3];
        bary_weights(geom,a.face,a.local,wa);
        bary_weights(geom,b.face,b.local,wb);
        phi=heat_solve(mesh,a.face,wa,geom,&lap,&heat);
        ok=phi!=NULL;
        if (ok) {
            bool converged=false;
            ok=trace_path(mesh,geom,phi,b.face,b.local,a.face,a.local,ring,vf_offset,&local,&converged);
        }
    }
    if (ok && local.count>0) {
        measure->path=malloc(local.count*sizeof(Vec));
        ok=measure->path!=NULL;
        if (ok) {
            for (size_t i=0;i<local.count;i++)
                measure->path[i]=object_to_world(object,local.items[local.count-1-i]);
            measure->path_count=local.count;
            float total=0;
            for (size_t i=1;i<local.count;i++) total+=length3(subtract(local.items[i],local.items[i-1]));
            measure->length=total*object->scale;
            measure->reachable=true;
        }
    }
    free(local.items);
    free(phi);
    csr_free(&lap); csr_free(&heat);
    free(geom);
    if (ring) { free(ring[0]); free(ring); }
    free(vf_offset);
    return ok;
}
