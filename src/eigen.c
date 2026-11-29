#include "foundry.h"
#include <math.h>
#include <string.h>

/* 对称矩阵 a[n][n] 的 Jacobi 特征分解：a = V diag(eigenvalues) V^T。
   列 v[*][k] 为第 k 个特征向量，特征值升序排列。n 仅用于 3 或 4。 */
bool symmetric_eigen(float a[4][4],float eigenvalues[4],float v[4][4],int n) {
    float work[4][4];
    for (int i=0;i<n;i++) for (int j=0;j<n;j++) {
        work[i][j]=a[i][j];
        v[i][j]=i==j ? 1.0f : 0.0f;
    }
    for (int sweep=0;sweep<60;sweep++) {
        float off=0;
        for (int p=0;p<n;p++) for (int q=p+1;q<n;q++) off+=work[p][q]*work[p][q];
        if (off<=1e-20f) break;
        for (int p=0;p<n;p++) for (int q=p+1;q<n;q++) {
            if (fabsf(work[p][q])<1e-30f) continue;
            float gap=work[q][q]-work[p][p];
            float t;
            if (fabsf(gap)<1e-30f) t=1;
            else {
                float theta=gap/(2*work[p][q]);
                t=(theta>=0 ? 1 : -1)/(fabsf(theta)+sqrtf(theta*theta+1));
            }
            float c=1/sqrtf(t*t+1), s=t*c;
            float app=work[p][p], aqq=work[q][q], apq=work[p][q];
            work[p][p]=app-t*apq;
            work[q][q]=aqq+t*apq;
            work[p][q]=work[q][p]=0;
            for (int k=0;k<n;k++) if (k!=p && k!=q) {
                float akp=work[k][p], akq=work[k][q];
                work[k][p]=work[p][k]=c*akp-s*akq;
                work[q][k]=s*akp+c*akq;
                work[k][q]=work[q][k];
            }
            for (int k=0;k<n;k++) {
                float vkp=v[k][p], vkq=v[k][q];
                v[k][p]=c*vkp-s*vkq;
                v[k][q]=s*vkp+c*vkq;
            }
        }
    }
    float vals[4];
    for (int i=0;i<n;i++) vals[i]=work[i][i];
    for (int i=0;i<n;i++) for (int j=i+1;j<n;j++) if (vals[j]<vals[i]) {
        float tmp=vals[i]; vals[i]=vals[j]; vals[j]=tmp;
        for (int k=0;k<n;k++) { tmp=v[k][i]; v[k][i]=v[k][j]; v[k][j]=tmp; }
    }
    for (int i=0;i<n;i++) {
        if (!isfinite(vals[i])) return false;
        eigenvalues[i]=vals[i];
    }
    return true;
}
