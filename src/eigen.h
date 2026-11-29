#ifndef EIGEN_H
#define EIGEN_H
#include "foundry.h"
/* 对称矩阵 Jacobi 特征分解，特征值升序，v 的列为特征向量，n 取 3 或 4 */
bool symmetric_eigen(float a[4][4],float eigenvalues[4],float v[4][4],int n);
#endif
