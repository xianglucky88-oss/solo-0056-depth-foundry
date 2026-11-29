#include "foundry.h"
#include <math.h>
#include <stdlib.h>

/*
 * 截面环构建：
 * 1. 对每个严格横跨切面的三角面，求两条交线并吸附到切面；
 * 2. 带容差的点池把不同三角面在共享棱上的数值交点合并为同一顶点；
 * 3. 重合交线按节点对去重（流形内部棱被两个面共享），再为每条唯一交线建一对半边，
 *    流形内部顶点恰有两条出半边，开放壳边界顶点只有一条；
 * 4. 沿半边追踪闭合环；遇到度数 1 的边界则链不闭合，整条丢弃，不补面；
 * 5. 闭合环交给逐像素奇偶填充，嵌套闭壳由此得到实体/空腔交替的截面。
 */

/*
 * 同一几何棱被相邻三角面各存一份顶点，两份解析交点的浮点误差在 1e-6 量级；
 * 容差取 2e-4，足以吸收该误差，又远小于物体（约 1 单位）上的真实相邻特征。
 */
#define MERGE_EPS 2.0e-4f

typedef struct { Vec start,end; bool used; } HalfEdge;
typedef struct { Vec point; size_t half[2]; int degree; } Node;
typedef struct { size_t a,b; } EdgePair;

typedef struct {
    Vec *raw_a, *raw_b; size_t raw_count, raw_capacity;
    EdgePair *pairs; size_t pair_count, pair_capacity;
    HalfEdge *halves;
    Node *nodes; size_t node_count, node_capacity;
} Builder;

static bool raw_push(Builder *b,Vec pa,Vec pb) {
    Vec delta=subtract(pb,pa);
    if (dot(delta,delta)<MERGE_EPS*MERGE_EPS) return true; /* 退化交线（擦过一条边），忽略 */
    if (b->raw_count==b->raw_capacity) {
        size_t next=b->raw_capacity ? b->raw_capacity*2 : 128;
        Vec *ra=realloc(b->raw_a,next*sizeof(*ra));
        Vec *rb=realloc(b->raw_b,next*sizeof(*rb));
        if (!ra || !rb) { free(ra); free(rb); return false; }
        b->raw_a=ra; b->raw_b=rb; b->raw_capacity=next;
    }
    b->raw_a[b->raw_count]=pa;
    b->raw_b[b->raw_count]=pb;
    b->raw_count++;
    return true;
}

static size_t node_of(const Builder *b,Vec p) {
    for (size_t i=0;i<b->node_count;i++) {
        Vec delta=subtract(b->nodes[i].point,p);
        if (dot(delta,delta)<MERGE_EPS*MERGE_EPS) return i;
    }
    return (size_t)-1;
}

static bool intern(Builder *b,Vec p,size_t *index) {
    size_t found=node_of(b,p);
    if (found!=(size_t)-1) { *index=found; return true; }
    if (b->node_count==b->node_capacity) {
        size_t next=b->node_capacity ? b->node_capacity*2 : 128;
        Node *nodes=realloc(b->nodes,next*sizeof(*nodes));
        if (!nodes) return false;
        b->nodes=nodes; b->node_capacity=next;
    }
    size_t idx=b->node_count++;
    b->nodes[idx]=(Node){p,{(size_t)-1,(size_t)-1},0};
    *index=idx;
    return true;
}

static bool pair_push(Builder *b,size_t u,size_t v) {
    for (size_t i=0;i<b->pair_count;i++) {
        if ((b->pairs[i].a==u && b->pairs[i].b==v) ||
            (b->pairs[i].a==v && b->pairs[i].b==u)) return true; /* 重合交线去重 */
    }
    if (b->pair_count==b->pair_capacity) {
        size_t next=b->pair_capacity ? b->pair_capacity*2 : 128;
        EdgePair *pairs=realloc(b->pairs,next*sizeof(*pairs));
        if (!pairs) return false;
        b->pairs=pairs; b->pair_capacity=next;
    }
    b->pairs[b->pair_count++]=(EdgePair){u,v};
    return true;
}

static bool loops_grow(Loops *out) {
    if (out->count==out->capacity) {
        size_t next=out->capacity ? out->capacity*2 : 8;
        Loop *loops=realloc(out->loops,next*sizeof(*loops));
        if (!loops) return false;
        out->loops=loops; out->capacity=next;
    }
    return true;
}

static bool loop_push(Loop *loop,Vec p) {
    Vec *points=realloc(loop->points,(loop->count+1)*sizeof(*points));
    if (!points) return false;
    loop->points=points;
    loop->points[loop->count++]=p;
    return true;
}

/* 从指定节点开始追踪闭合环。
   关键：每个节点必须选“既不是来路半边、也不是来路反向半边”的出半边，
   否则会沿原路折返，把一个连通环拆成多个 2 节点小环。 */
static bool trace_loop(Builder *b,size_t start_node,Loops *out) {
    Loop loop={0};
    bool okay=true, closed=false;
    size_t node=start_node;
    size_t incoming=(size_t)-1;
    size_t guard=0, max_steps=b->node_count+2;
    do {
        if (guard++>max_steps) { okay=false; break; }
        if (!loop_push(&loop,b->nodes[node].point)) { okay=false; break; }
        size_t reverse=incoming==(size_t)-1 ? (size_t)-1 : (incoming^1);
        size_t next_half=(size_t)-1;
        for (int i=0;i<b->nodes[node].degree;i++) {
            size_t candidate=b->nodes[node].half[i];
            if (candidate==incoming || candidate==reverse) continue;
            next_half=candidate;
            break;
        }
        if (next_half==(size_t)-1) { okay=false; break; }
        if (b->halves[next_half].used) { okay=false; break; }
        b->halves[next_half].used=true;
        size_t next_node=node_of(b,b->halves[next_half].end);
        if (next_node==(size_t)-1 || b->nodes[next_node].degree==1) { okay=false; break; }
        incoming=next_half;
        node=next_node;
        if (node==start_node) { closed=true; break; }
    } while (true);
    if (okay && closed && loop.count>=3 && loops_grow(out)) {
        out->loops[out->count++]=loop;
        return true;
    }
    free(loop.points);
    return false;
}

void section_loops(const Mesh *mesh,ClipPlane plane,Loops *out) {
    *out=(Loops){0};
    Builder b={0};
    /* 第一遍：收集所有横跨三角面的交线 */
    for (size_t f=0;f<mesh->count;f++) {
        const Triangle *tri=&mesh->faces[f];
        float d[3];
        int side[3], crossings=0;
        for (int i=0;i<3;i++) {
            d[i]=plane_distance(plane,tri->v[i]);
            side[i]=d[i]>1e-6f ? 1 : (d[i]<-1e-6f ? -1 : 0);
        }
        for (int i=0;i<3;i++) {
            int j=(i+1)%3;
            if (side[i]!=0 && side[j]!=0 && side[i]!=side[j]) crossings++;
        }
        if (crossings<2) continue; /* 完全一侧、共面或只擦过顶点/边：无截面 */
        Vec hits[2]; size_t hit_count=0;
        for (int i=0;i<3 && hit_count<2;i++) {
            int j=(i+1)%3;
            if (side[i]!=0 && side[j]!=0 && side[i]!=side[j]) {
                float t=d[i]/(d[i]-d[j]);
                Vec p=add(tri->v[i],scale(subtract(tri->v[j],tri->v[i]),t));
                p=subtract(p,scale(plane.normal,plane_distance(plane,p))); /* 吸附到切面 */
                hits[hit_count++]=p;
            } else if (side[i]==0 && side[j]!=0) {
                hits[hit_count++]=tri->v[i]; /* 端点本就在面上，直接复用 */
            } else if (side[j]==0 && side[i]!=0) {
                hits[hit_count++]=tri->v[j];
            }
        }
        if (hit_count!=2) continue;
        if (!raw_push(&b,hits[0],hits[1])) { loops_destroy(out); goto fail; }
    }
    if (b.raw_count==0) goto done;
    /* 第二遍：建立容差点池，交线映射成节点对并去重 */
    for (size_t i=0;i<b.raw_count;i++) {
        size_t u,v;
        if (!intern(&b,b.raw_a[i],&u) || !intern(&b,b.raw_b[i],&v)) goto fail;
        if (u==v) continue;
        if (!pair_push(&b,u,v)) goto fail;
    }
    /* 第三遍：唯一交线生成半边表并登记节点度数。
       非流形节点（度数>2）只让相关半边作废，不影响其他正常闭合环。 */
    b.halves=calloc(b.pair_count*2,sizeof(*b.halves));
    if (!b.halves) goto fail;
    for (size_t i=0;i<b.pair_count;i++) {
        size_t u=b.pairs[i].a, v=b.pairs[i].b;
        if (b.nodes[u].degree>=2 || b.nodes[v].degree>=2) continue; /* 异常交线：跳过 */
        Vec pu=b.nodes[u].point, pv=b.nodes[v].point;
        size_t h0=i*2, h1=i*2+1;
        b.halves[h0]=(HalfEdge){pu,pv,false};
        b.halves[h1]=(HalfEdge){pv,pu,false};
        b.nodes[u].half[b.nodes[u].degree++]=h0;
        b.nodes[v].half[b.nodes[v].degree++]=h1;
    }
    /* 第四遍：从每个尚未访问的内部节点出发追踪闭合环；度数 1 的开放边界不补面 */
    for (size_t n=0;n<b.node_count;n++) {
        if (b.nodes[n].degree!=2) continue;
        bool touched=false;
        for (int i=0;i<b.nodes[n].degree;i++)
            if (b.halves[b.nodes[n].half[i]].used) touched=true;
        if (touched) continue;
        trace_loop(&b,n,out);
    }
done:
    free(b.raw_a); free(b.raw_b); free(b.pairs); free(b.halves); free(b.nodes);
    return;
fail:
    loops_destroy(out);
    free(b.raw_a); free(b.raw_b); free(b.pairs); free(b.halves); free(b.nodes);
}

void loops_destroy(Loops *loops) {
    for (size_t i=0;i<loops->count;i++) free(loops->loops[i].points);
    free(loops->loops);
    *loops=(Loops){0};
}
