/**
 * @file fir-zd-vf.c
 * @brief Z-domain real-valued vector fitting implementation.
 */
/*
 * fir-zd-vf.c
 *
 * Real-valued Vector Fitting algorithm (Z-domain)
 * C implementation using double precision
 *
 * Created on: Dec 12, 2025
 * Author: expicmt
 *
 * Implements:
 *   - QR decomposition based least squares
 *   - QR iteration for eigenvalues (pole relocation)
 *
 * It is a result code of a proposed algorithm in an article
 *
 * A Discrete Data-Driven Transfer Function Identification Vector
 * Fitting Technique with FIR Correction for DC-DC Converters
 *
 * Manuscript ID
 * Submitted On
 * IEEE Transactions on Power Delivery
 * Regular Paper
 */

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <math.h>
#include <float.h>

#include "fir-zd-vf.h"

/*============================================================================
 * Private helper macros
 *============================================================================*/

#define MAT_IDX(row, col, numCols)  ((row) * (numCols) + (col))
#define CPLX_THRESH  1e-10

static void vf_memset(void *dst, int value, size_t size)
{
#if defined(__STDC_LIB_EXT1__)
    (void)memset_s(dst, size, value, size);
#else
    memset(dst, value, size); /* NOLINT(clang-analyzer-security.insecureAPI.DeprecatedOrUnsafeBufferHandling) */
#endif
}

static void vf_memcpy(void *dst, size_t dst_size, const void *src, size_t src_size)
{
#if defined(__STDC_LIB_EXT1__)
    (void)memcpy_s(dst, dst_size, src, src_size);
#else
    (void)dst_size;
    memcpy(dst, src, src_size); /* NOLINT(clang-analyzer-security.insecureAPI.DeprecatedOrUnsafeBufferHandling) */
#endif
}

/*============================================================================
 * Initialization functions
 *============================================================================*/

/** @brief Initialize workspace buffers to zero. */
void vf_init_workspace(vf_workspace_t *ws)
{
  if (ws == NULL) {
      return;
  }
  /* Zero out all workspace memory */
  vf_memset(ws, 0, sizeof(*ws));
}

/** @brief Initialize configuration with defaults and user orders. */
void vf_init_config(vf_config_t *cfg, double Ts, uint16_t no, uint16_t nr, uint16_t nc)
{
    cfg->Ts = Ts;
    cfg->nr = nr;
    cfg->nc = nc;
    cfg->no = no;
    cfg->epsilon_w = CONVERGENCE_THRESHOLD_WEIGHT_FUNCTION;
    cfg->epsilon_H = CONVERGENCE_THRESHOLD_MSE_FUNCTION;
    cfg->iter_max = MAXIMUM_ITERATION_NUMBER;
    cfg->enforce_poles_stab = ENFORCE_POLES_STABILITY;
    cfg->maxorder = nr + nc;
}

/*============================================================================
 * Complex pole initialization
 *============================================================================*/

static void vf_init_complex_conj_poles_z(
    vf_complex_t *poles_z,
    uint16_t nc,
    const double *w,
    uint16_t N,
    double Ts,
    double alpha)
{
    uint16_t n;
    double w_start = w[0];
    double w_end = w[N - 1];
    vf_complex_t poles_s;
    vf_complex_t num, den;
    double Ts_half = Ts / 2.0;
    
    if (nc == 0) return;
    
    uint16_t n_pairs = nc / 2;
    
    /* Case 1: starts from zero frequency */
    if (w_start == 0.0) {
        for (n = 0; n < nc; n++) {
            if (n < n_pairs) {
                /* First half: poles with positive imaginary part */
                double wn = (w_end / (double)n_pairs) * (double)(n + 1);
                poles_s.re = -alpha * wn;
                poles_s.im = wn;
            } else {
                /* Second half: complex conjugates */
                poles_s = vf_cplx_conj(poles_z[n - n_pairs]);
                poles_z[n] = poles_s;
                continue;
            }
            /* Bilinear transform: z = (1 + s*Ts/2) / (1 - s*Ts/2) */
            num = vf_cplx(1.0 + poles_s.re * Ts_half, poles_s.im * Ts_half);
            den = vf_cplx(1.0 - poles_s.re * Ts_half, -poles_s.im * Ts_half);
            poles_z[n] = vf_cplx_div(num, den);
        }
    }
    /* Case 2: frequency vector starts from nonzero value */
    else {
        /* 
         * Match MATLAB's pole placement exactly:
         * wn = w(1) + ((w(end)-w(1)) / (N/2)) * (n-1)
         * where n goes from 1 to N/2 in MATLAB (so n-1 = 0, 1, 2, ...)
         * In C, n goes from 0 to n_pairs-1, so use n directly
         *
         * Note: This places the first pole at w(1), which causes ill-conditioning
         * in the first iteration. MATLAB handles this with its solver.
         */
        for (n = 0; n < nc; n++) {
            if (n < n_pairs) {
                double wn = w_start + ((w_end - w_start) / (double)n_pairs) * (double)n;
                poles_s.re = -alpha * wn;
                poles_s.im = wn;
            } else {
                poles_s = vf_cplx_conj(poles_z[n - n_pairs]);
                poles_z[n] = poles_s;
                continue;
            }
            /* Bilinear transform */
            num = vf_cplx(1.0 + poles_s.re * Ts_half, poles_s.im * Ts_half);
            den = vf_cplx(1.0 - poles_s.re * Ts_half, -poles_s.im * Ts_half);
            poles_z[n] = vf_cplx_div(num, den);
        }
    }
}

/*============================================================================
 * PHI matrix construction
 *============================================================================*/

/* phi(w, p) = 1 / (1 - p * z^{-1}) for REAL pole p */
static vf_complex_t phi_real_pole(double w, double p, double Ts)
{
    vf_complex_t z = vf_z_of_w(w, Ts);
    vf_complex_t z_inv = vf_z_inv_unit(z);  /* z^{-1} = conj(z) for |z|=1 */
    
    /* denom = 1 - p * z^{-1} */
    vf_complex_t denom = vf_cplx(1.0 - p * z_inv.re, -p * z_inv.im);
    
    /* 1 / denom */
    return vf_cplx_div(vf_cplx(1.0, 0.0), denom);
}

/* phi(w, p) = 1 / (1 - p * z^{-1}) for COMPLEX pole p */
static vf_complex_t phi_cplx_pole(double w, vf_complex_t p, double Ts)
{
    vf_complex_t z = vf_z_of_w(w, Ts);
    vf_complex_t z_inv = vf_z_inv_unit(z);

    /* p * z^{-1} */
    vf_complex_t pz = vf_cplx_mul(p, z_inv);

    /* denom = 1 - p * z^{-1} */
    vf_complex_t denom = vf_cplx(1.0 - pz.re, -pz.im);

    return vf_cplx_div(vf_cplx(1.0, 0.0), denom);
}

static void vf_build_phi_c(
    double *phi_re,
    double *phi_im,
    const double *w,
    const vf_complex_t *poles_c,
    double Ts,
    uint16_t N,
    uint16_t nc)
{
    uint16_t i, k;
    uint16_t n_pairs = nc / 2;
    
    if (nc == 0 || (nc % 2) != 0) return;
    
    for (i = 0; i < N; i++) {
        for (k = 0; k < n_pairs; k++) {
            /* Poles are stored as [p1, p2, ..., conj(p1), conj(p2), ...]
             * so p is at index k, and its conjugate pc is at index k + n_pairs */
            vf_complex_t p = poles_c[k];
            vf_complex_t pc = poles_c[k + n_pairs];  /* conjugate */
            
            vf_complex_t phi_p = phi_cplx_pole(w[i], p, Ts);
            vf_complex_t phi_pc = phi_cplx_pole(w[i], pc, Ts);
            
#ifdef DEBUG_PC_CMD
            if (i == 0 && k == 0) {
                printf("vf_build_phi_c debug (i=0, k=0):\n");
                printf("  p  = (%14.6e, %14.6e)\n", p.re, p.im);
                printf("  pc = (%14.6e, %14.6e)\n", pc.re, pc.im);
                printf("  phi_p  = (%14.6e, %14.6e)\n", phi_p.re, phi_p.im);
                printf("  phi_pc = (%14.6e, %14.6e)\n", phi_pc.re, phi_pc.im);
            }
#endif
            
            /* Real-valued representation:
             * Column 2k:   phi_p + phi_pc  (real combination)
             * Column 2k+1: j*(phi_p - phi_pc) (imaginary combination)
             */
            vf_complex_t sum = vf_cplx_add(phi_p, phi_pc);
            vf_complex_t diff = vf_cplx_sub(phi_p, phi_pc);
            vf_complex_t j_diff = vf_cplx(0.0, 1.0);
            j_diff = vf_cplx_mul(j_diff, diff);
            
#ifdef DEBUG_PC_CMD
            if (i == 0 && k == 0) {
                printf("  sum  = (%14.6e, %14.6e)\n", sum.re, sum.im);
                printf("  diff = (%14.6e, %14.6e)\n", diff.re, diff.im);
                printf("  j*diff = (%14.6e, %14.6e)\n", j_diff.re, j_diff.im);
            }
#endif
            
            /* Store in real/imag arrays */
            phi_re[i * nc + 2 * k] = sum.re;
            phi_im[i * nc + 2 * k] = sum.im;
            phi_re[i * nc + 2 * k + 1] = j_diff.re;
            phi_im[i * nc + 2 * k + 1] = j_diff.im;
        }
    }
}

/*============================================================================
 * Matrix A construction for pole relocation
 *============================================================================*/

static void vf_build_matrix_A(
    double *A,
    const double *poles_r,
    const vf_complex_t *poles_c,
    uint16_t nr,
    uint16_t nc)
{
    uint16_t n = nr + nc;
    uint16_t i, k;
    
    /* Zero out matrix */
    vf_memset(A, 0, n * n * sizeof(double));
    
    /* Real poles: diagonal entries */
    for (i = 0; i < nr; i++) {
        A[MAT_IDX(i, i, n)] = poles_r[i];
    }
    
    /* Complex conjugate poles: 2x2 blocks
     * Poles are stored as [p1, p2, ..., conj(p1), conj(p2), ...]
     * so p is at index k (not 2*k) */
    for (k = 0; k < nc / 2; k++) {
        uint16_t idx = nr + 2 * k;
        vf_complex_t p = poles_c[k];
        
        /* 2x2 block: [re(p), im(p); -im(p), re(p)] */
        A[MAT_IDX(idx, idx, n)] = p.re;
        A[MAT_IDX(idx, idx + 1, n)] = p.im;
        A[MAT_IDX(idx + 1, idx, n)] = -p.im;
        A[MAT_IDX(idx + 1, idx + 1, n)] = p.re;
    }
}

/*============================================================================
 * QR with Column Pivoting (QRPT) based least squares solver
 * 
 * Provides numerically stable solution for rank-deficient systems
 *============================================================================*/

/* Householder transformation
 * Input: v[0..n-1]
 * Output: v[0] = -sign(v[0])*||v||, v[1..n-1] = Householder vector
 * Returns: tau (Householder coefficient)
 */
static double householder_transform(double *v, uint16_t n)
{
    if (n == 1) {
        return 0.0;
    }
    
    /* Compute norm of v[1..n-1] */
    double xnorm = 0.0;
    for (uint16_t i = 1; i < n; i++) {
        xnorm += v[i] * v[i];
    }
    xnorm = sqrt(xnorm);
    
    if (xnorm == 0.0) {
        return 0.0;
    }
    
    double alpha = v[0];
    double sign = (alpha >= 0.0) ? 1.0 : -1.0;
    double beta = -sign * sqrt(alpha * alpha + xnorm * xnorm);
    double tau = (beta - alpha) / beta;
    
    double s = alpha - beta;
    if (fabs(s) > DBL_MIN) {
        double inv_s = 1.0 / s;
        for (uint16_t i = 1; i < n; i++) {
            v[i] *= inv_s;
        }
    } else {
        /* Handle underflow */
        double scale = DBL_EPSILON / s;
        for (uint16_t i = 1; i < n; i++) {
            v[i] *= scale;
        }
        double inv_scale = 1.0 / DBL_EPSILON;
        for (uint16_t i = 1; i < n; i++) {
            v[i] *= inv_scale;
        }
    }
    
    v[0] = beta;
    return tau;
}

/* Apply Householder transformation H = I - tau*v*v^T to matrix A from left */
static void householder_hm(
    double tau,
    const double *v,
    double *A,
    uint16_t m_start,
    uint16_t m_total,
    uint16_t n_start,
    uint16_t n_total,
    uint16_t lda)
{
    if (tau == 0.0) return;
    
    uint16_t m_len = m_total - m_start;
    
    for (uint16_t j = n_start; j < n_total; j++) {
        /* Compute w_j = v^T * A(:,j) where v[0] = 1 */
        double wj = A[m_start * lda + j];  /* v[0] = 1 */
        for (uint16_t i = 1; i < m_len; i++) {
            wj += v[i] * A[(m_start + i) * lda + j];
        }
        
        /* A(:,j) = A(:,j) - tau * v * w_j */
        A[m_start * lda + j] -= tau * wj;  /* v[0] = 1 */
        for (uint16_t i = 1; i < m_len; i++) {
            A[(m_start + i) * lda + j] -= tau * v[i] * wj;
        }
    }
}

/* Apply Q^T to vector b (in-place) */
static void apply_QT_vec(
    const double *QR,
    const double *tau,
    double *b,
    uint16_t m,
    uint16_t n,
    uint16_t lda)
{
    uint16_t k = (m < n) ? m : n;
    
    for (uint16_t i = 0; i < k; i++) {
        if (tau[i] == 0.0) continue;
        
        /* Compute w = v^T * b where v[0] = 1 */
        double w = b[i];  /* v[0] = 1 */
        for (uint16_t j = i + 1; j < m; j++) {
            w += QR[j * lda + i] * b[j];
        }
        
        /* b = b - tau * v * w */
        b[i] -= tau[i] * w;
        for (uint16_t j = i + 1; j < m; j++) {
            b[j] -= tau[i] * QR[j * lda + i] * w;
        }
    }
}

/* Compute column norm */
static double col_norm(const double *A, uint16_t col, uint16_t row_start, uint16_t m, uint16_t lda)
{
    double sum = 0.0;
    for (uint16_t i = row_start; i < m; i++) {
        double val = A[i * lda + col];
        sum += val * val;
    }
    return sqrt(sum);
}

/* Swap columns i and j in matrix A */
static void swap_columns(double *A, uint16_t col_i, uint16_t col_j, uint16_t m, uint16_t lda)
{
    for (uint16_t row = 0; row < m; row++) {
        double tmp = A[row * lda + col_i];
        A[row * lda + col_i] = A[row * lda + col_j];
        A[row * lda + col_j] = tmp;
    }
}

/* Estimate rank from diagonal of R */
static uint16_t estimate_rank(const double *R, uint16_t n, uint16_t lda, double tol)
{
    uint16_t rank = 0;
    for (uint16_t i = 0; i < n; i++) {
        if (fabs(R[i * lda + i]) > tol) {
            rank++;
        }
    }
    return rank;
}

static vf_status vf_solve_least_squares(
    double *A,
    double *b,
    double *x,
    uint16_t m,
    uint16_t n,
    vf_workspace_t *ws)
{
    uint16_t i, j, k;

    if (m < n) {
        return VF_MATH_SIZE_MISMATCH;
    }
    if (n == 0) {
        return VF_MATH_SUCCESS;
    }

    /*
     * Use QR with column pivoting for better numerical stability than
     * normal equations, especially for ill-conditioned systems.
     */
    double *R = ws->R_data;
    double *tau = ws->tau_data;
    double *col_norms = ws->col_norms;
    uint16_t *perm = ws->perm_data;
    double *tmp = ws->tmpA_data;

    vf_memcpy(R, (size_t)m * (size_t)n * sizeof(double),
              A, (size_t)m * (size_t)n * sizeof(double));

    for (j = 0; j < n; j++) {
        perm[j] = j;
        col_norms[j] = col_norm(R, j, 0, m, n);
    }

    uint16_t kmax = (m < n) ? m : n;
    for (k = 0; k < kmax; k++) {
        /* Pivot: select column with largest norm */
        uint16_t jmax = k;
        double max_norm = col_norms[k];
        for (j = k + 1; j < n; j++) {
            if (col_norms[j] > max_norm) {
                max_norm = col_norms[j];
                jmax = j;
            }
        }
        if (jmax != k) {
            swap_columns(R, k, jmax, m, n);
            double tmp_norm = col_norms[k];
            col_norms[k] = col_norms[jmax];
            col_norms[jmax] = tmp_norm;
            uint16_t tmp_perm = perm[k];
            perm[k] = perm[jmax];
            perm[jmax] = tmp_perm;
        }

        /* Build Householder vector for column k (rows k..m-1) */
        for (i = k; i < m; i++) {
            tmp[i - k] = R[i * n + k];
        }
        tau[k] = householder_transform(tmp, m - k);

        /* Store reflector in R */
        R[k * n + k] = tmp[0];
        for (i = k + 1; i < m; i++) {
            R[i * n + k] = tmp[i - k];
        }

        /* Apply reflector to remaining columns */
        householder_hm(tau[k], tmp, R, k, m, k + 1, n, n);

        /* Update column norms */
        for (j = k + 1; j < n; j++) {
            col_norms[j] = col_norm(R, j, k + 1, m, n);
        }
    }

    /* Apply Q^T to b (in-place) */
    apply_QT_vec(R, tau, b, m, n, n);

    /* Estimate rank using diagonal of R */
    double max_diag = 0.0;
    for (i = 0; i < kmax; i++) {
        double diag = fabs(R[i * n + i]);
        if (diag > max_diag) max_diag = diag;
    }
    if (max_diag < DBL_MIN) max_diag = 1.0;
    double tol = (double)((m > n) ? m : n) * DBL_EPSILON * max_diag;
    uint16_t rank = estimate_rank(R, kmax, n, tol);

    /* Solve R(1:rank,1:rank) * y = b(1:rank) */
    double *y = ws->tmpA_data;
    for (i = 0; i < n; i++) y[i] = 0.0;
    if (rank > 0) {
        for (i = rank; i > 0; i--) {
            uint16_t idx = i - 1;
            double sum = b[idx];
            for (j = idx + 1; j < rank; j++) {
                sum -= R[idx * n + j] * y[j];
            }
            y[idx] = sum / R[idx * n + idx];
        }
    }

    /* Undo column pivoting */
    for (i = 0; i < n; i++) {
        x[perm[i]] = y[i];
    }

#ifdef DEBUG_PC_CMD
    printf("\nvf_solve_least_squares (QRCP) debug:\n");
    printf("  Matrix dimensions: m=%u, n=%u, rank=%u\n", m, n, rank);
    printf("  tol = %e\n", tol);
#endif

    return VF_MATH_SUCCESS;
}

/*============================================================================
 * Eigenvalue computation using Francis QR iteration with shifts
 *============================================================================*/

/* Reduce matrix to upper Hessenberg form using Householder transformations */
static void hessenberg_reduction(double *H, uint16_t n, double *work)
{
    uint16_t k, i, j;
    
    for (k = 0; k < n - 2; k++) {
        /* Compute Householder vector for column k, rows k+1 to n-1 */
        double scale = 0.0;
        for (i = k + 1; i < n; i++) {
            scale += fabs(H[MAT_IDX(i, k, n)]);
        }
        
        if (scale < 1e-15) continue;
        
        /* Compute norm of v */
        double norm_sq = 0.0;
        for (i = k + 1; i < n; i++) {
            work[i] = H[MAT_IDX(i, k, n)] / scale;
            norm_sq += work[i] * work[i];
        }
        double norm = sqrt(norm_sq);
        
        /* Choose sign to avoid cancellation */
        double sign = (work[k + 1] >= 0.0) ? 1.0 : -1.0;
        double alpha = sign * norm;
        
        /* Compute u = v - alpha * e1, where v is the vector to zero */
        double u1 = work[k + 1] + alpha;
        work[k + 1] = u1;
        
        /* Compute tau = 2 / ||u||^2 */
        double u_norm_sq = u1 * u1;
        for (i = k + 2; i < n; i++) {
            u_norm_sq += work[i] * work[i];
        }
        
        if (u_norm_sq < 1e-30) continue;
        
        double tau = 2.0 / u_norm_sq;
        
        /* Apply H = (I - tau * u * u^T) * H from left */
        for (j = k; j < n; j++) {
            double dot = 0.0;
            for (i = k + 1; i < n; i++) {
                dot += work[i] * H[MAT_IDX(i, j, n)];
            }
            for (i = k + 1; i < n; i++) {
                H[MAT_IDX(i, j, n)] -= tau * work[i] * dot;
            }
        }
        
        /* Apply H = H * (I - tau * u * u^T) from right */
        for (i = 0; i < n; i++) {
            double dot = 0.0;
            for (j = k + 1; j < n; j++) {
                dot += H[MAT_IDX(i, j, n)] * work[j];
            }
            for (j = k + 1; j < n; j++) {
                H[MAT_IDX(i, j, n)] -= tau * dot * work[j];
            }
        }
        
        /* Set subdiagonal */
        H[MAT_IDX(k + 1, k, n)] = -sign * norm * scale;
        for (i = k + 2; i < n; i++) {
            H[MAT_IDX(i, k, n)] = 0.0;
        }
    }
}

/* Apply Givens rotation to zero H[i2, j] using H[i1, j] */
static void apply_givens(double *H, uint16_t n, uint16_t i1, uint16_t i2,
                         double c, double s, int from_left)
{
    uint16_t j;
    if (from_left) {
        /* Apply G^T * H (affects rows i1 and i2) */
        for (j = 0; j < n; j++) {
            double t1 = H[MAT_IDX(i1, j, n)];
            double t2 = H[MAT_IDX(i2, j, n)];
            H[MAT_IDX(i1, j, n)] = c * t1 + s * t2;
            H[MAT_IDX(i2, j, n)] = -s * t1 + c * t2;
        }
    } else {
        /* Apply H * G (affects columns i1 and i2) */
        for (j = 0; j < n; j++) {
            double t1 = H[MAT_IDX(j, i1, n)];
            double t2 = H[MAT_IDX(j, i2, n)];
            H[MAT_IDX(j, i1, n)] = c * t1 + s * t2;
            H[MAT_IDX(j, i2, n)] = -s * t1 + c * t2;
        }
    }
}

/* Compute eigenvalues of 2x2 matrix [[a,b],[c,d]] */
static void eig_2x2(double a, double b, double c, double d, 
                    double *re1, double *im1, double *re2, double *im2)
{
    double trace = a + d;
    double det = a * d - b * c;
    double disc = trace * trace - 4.0 * det;
    
    *re1 = trace / 2.0;
    *re2 = trace / 2.0;
    
    if (disc < 0) {
        double im_part = sqrt(-disc) / 2.0;
        *im1 = im_part;
        *im2 = -im_part;
    } else {
        *im1 = 0.0;
        *im2 = 0.0;
        double sqrt_disc = sqrt(disc) / 2.0;
        *re1 = trace / 2.0 + sqrt_disc;
        *re2 = trace / 2.0 - sqrt_disc;
    }
}

/* Francis implicit double-shift QR step for Hessenberg matrix
 * This handles complex conjugate eigenvalue pairs correctly without
 * computing complex arithmetic explicitly */
static void francis_qr_step(double *H, uint16_t n, uint16_t p, uint16_t q)
{
    /* p is the starting index, q is the ending index (exclusive) */
    /* Work on submatrix H[p:q, p:q] */
    uint16_t nn = q - p;
    if (nn < 2) return;
    
    uint16_t i, k, m;
    
    /* Get shifts from bottom 2x2 block - use both eigenvalues implicitly */
    double a = H[MAT_IDX(q - 2, q - 2, n)];
    double b = H[MAT_IDX(q - 2, q - 1, n)];
    double c = H[MAT_IDX(q - 1, q - 2, n)];
    double d = H[MAT_IDX(q - 1, q - 1, n)];
    
    double s = a + d;  /* trace = sum of shifts */
    double t = a * d - b * c;  /* det = product of shifts */
    
    /* First column of M = H^2 - s*H + t*I (implicit double shift) */
    double h00 = H[MAT_IDX(p, p, n)];
    double h10 = H[MAT_IDX(p + 1, p, n)];
    double h01 = H[MAT_IDX(p, p + 1, n)];
    double h11 = H[MAT_IDX(p + 1, p + 1, n)];
    double h21 = (p + 2 < q) ? H[MAT_IDX(p + 2, p + 1, n)] : 0.0;
    
    double x = h00 * h00 + h01 * h10 - s * h00 + t;
    double y = h10 * (h00 + h11 - s);
    double z = (p + 2 < q) ? h10 * h21 : 0.0;
    
    /* Chase the bulge down the matrix using Householder reflections */
    for (k = p; k < q - 1; k++) {
        uint16_t r = (k + 3 < q) ? 3 : q - k;  /* Size of Householder vector */
        
        if (k > p) {
            x = H[MAT_IDX(k, k - 1, n)];
            y = H[MAT_IDX(k + 1, k - 1, n)];
            z = (r == 3) ? H[MAT_IDX(k + 2, k - 1, n)] : 0.0;
        }
        
        /* Compute Householder reflection to zero y and z */
        double norm = sqrt(x * x + y * y + z * z);
        if (norm < 1e-15) continue;
        
        double sign = (x >= 0.0) ? 1.0 : -1.0;
        double u0 = x + sign * norm;
        double u1 = y;
        double u2 = z;
        
        double u_norm_sq = u0 * u0 + u1 * u1 + u2 * u2;
        if (u_norm_sq < 1e-30) continue;
        
        double tau = 2.0 / u_norm_sq;
        
        /* Apply reflection from left: (I - tau*u*u^T) * H */
        uint16_t col_start = (k > 0) ? k - 1 : 0;
        for (m = col_start; m < n; m++) {
            double dot = u0 * H[MAT_IDX(k, m, n)] + u1 * H[MAT_IDX(k + 1, m, n)];
            if (r == 3) dot += u2 * H[MAT_IDX(k + 2, m, n)];
            
            H[MAT_IDX(k, m, n)] -= tau * u0 * dot;
            H[MAT_IDX(k + 1, m, n)] -= tau * u1 * dot;
            if (r == 3) H[MAT_IDX(k + 2, m, n)] -= tau * u2 * dot;
        }
        
        /* Apply reflection from right: H * (I - tau*u*u^T) */
        uint16_t row_end = (k + r + 1 < q) ? k + r + 1 : q;
        if (row_end > n) row_end = n;
        for (m = 0; m < row_end; m++) {
            double dot = u0 * H[MAT_IDX(m, k, n)] + u1 * H[MAT_IDX(m, k + 1, n)];
            if (r == 3) dot += u2 * H[MAT_IDX(m, k + 2, n)];
            
            H[MAT_IDX(m, k, n)] -= tau * u0 * dot;
            H[MAT_IDX(m, k + 1, n)] -= tau * u1 * dot;
            if (r == 3) H[MAT_IDX(m, k + 2, n)] -= tau * u2 * dot;
        }
        
        /* Zero out the elements below the subdiagonal */
        if (k > p) {
            H[MAT_IDX(k + 1, k - 1, n)] = 0.0;
            if (r == 3) H[MAT_IDX(k + 2, k - 1, n)] = 0.0;
        }
    }
    
    /* Clean up: explicitly zero elements that should be zero */
    for (i = p + 2; i < q; i++) {
        for (k = p; k < i - 1; k++) {
            H[MAT_IDX(i, k, n)] = 0.0;
        }
    }
}

static vf_status vf_compute_eigenvalues(
    double *A,
    double *eig_re,
    double *eig_im,
    uint16_t n,
    vf_workspace_t *ws)
{
    uint16_t i;
    const uint16_t max_iter = 1000;
    double *H = ws->eig_A_data;
    double *work = ws->eig_work_data;
    
    if (n == 0) return VF_MATH_SUCCESS;
    if (n > VF_MAX_POLES) return VF_MATH_SIZE_MISMATCH;
    
    /* Initialize eigenvalues to zero */
    for (i = 0; i < n; i++) {
        eig_re[i] = 0.0;
        eig_im[i] = 0.0;
    }
    
    /* Special case: 1x1 */
    if (n == 1) {
        eig_re[0] = A[0];
        eig_im[0] = 0.0;
        return VF_MATH_SUCCESS;
    }
    
    /* Special case: 2x2 */
    if (n == 2) {
        eig_2x2(A[0], A[1], A[2], A[3], 
                &eig_re[0], &eig_im[0], &eig_re[1], &eig_im[1]);
        return VF_MATH_SUCCESS;
    }
    
    /* Copy A to H */
    vf_memcpy(H, n * n * sizeof(double),
              A, n * n * sizeof(double));
    
    /* Reduce to upper Hessenberg form */
    hessenberg_reduction(H, n, work);
    
#ifdef DEBUG_PC_CMD
    printf("  After Hessenberg reduction:\n");
    for (i = 0; i < n; i++) {
        printf("    Row %u:", i);
        for (uint16_t j = 0; j < n; j++) {
            printf(" %10.6f", H[MAT_IDX(i, j, n)]);
        }
        printf("\n");
    }
#endif
    
    /* QR iteration with deflation */
    uint16_t q = n;  /* Active submatrix is H[0:q, 0:q] */
    uint16_t iter = 0;
    
    while (q > 2 && iter < max_iter) {
        iter++;
        
        /* Check for convergence of last subdiagonal element */
        double tol = 1e-14 * (fabs(H[MAT_IDX(q - 2, q - 2, n)]) + 
                              fabs(H[MAT_IDX(q - 1, q - 1, n)]));
        if (tol < 1e-15) tol = 1e-15;
        
        if (fabs(H[MAT_IDX(q - 1, q - 2, n)]) < tol) {
            /* Deflate: eigenvalue at H[q-1, q-1] */
            eig_re[q - 1] = H[MAT_IDX(q - 1, q - 1, n)];
            eig_im[q - 1] = 0.0;
            q--;
            continue;
        }
        
        /* Check for 2x2 block at bottom */
        if (q >= 3) {
            double tol2 = 1e-14 * (fabs(H[MAT_IDX(q - 3, q - 3, n)]) + 
                                   fabs(H[MAT_IDX(q - 2, q - 2, n)]));
            if (tol2 < 1e-15) tol2 = 1e-15;
            
            if (fabs(H[MAT_IDX(q - 2, q - 3, n)]) < tol2) {
                /* Deflate 2x2 block */
                eig_2x2(H[MAT_IDX(q - 2, q - 2, n)], H[MAT_IDX(q - 2, q - 1, n)],
                        H[MAT_IDX(q - 1, q - 2, n)], H[MAT_IDX(q - 1, q - 1, n)],
                        &eig_re[q - 2], &eig_im[q - 2], &eig_re[q - 1], &eig_im[q - 1]);
                q -= 2;
                continue;
            }
        }
        
        /* Find start of active block (check for negligible subdiagonals) */
        uint16_t p = 0;
        for (i = q - 2; i > 0; i--) {
            double tol_i = 1e-14 * (fabs(H[MAT_IDX(i - 1, i - 1, n)]) + 
                                    fabs(H[MAT_IDX(i, i, n)]));
            if (tol_i < 1e-15) tol_i = 1e-15;
            
            if (fabs(H[MAT_IDX(i, i - 1, n)]) < tol_i) {
                p = i;
                break;
            }
        }
        
        /* Apply Francis QR step */
        francis_qr_step(H, n, p, q);
    }
    
    /* Handle remaining 2x2 or 1x1 block */
    if (q == 2) {
        eig_2x2(H[MAT_IDX(0, 0, n)], H[MAT_IDX(0, 1, n)],
                H[MAT_IDX(1, 0, n)], H[MAT_IDX(1, 1, n)],
                &eig_re[0], &eig_im[0], &eig_re[1], &eig_im[1]);
    } else if (q == 1) {
        eig_re[0] = H[MAT_IDX(0, 0, n)];
        eig_im[0] = 0.0;
    }
    
    /* Final pass: scan the quasi-upper triangular matrix for 2x2 blocks
     * that should yield complex eigenvalues. This catches cases where
     * the deflation extracted real eigenvalues that should be complex pairs */
    i = 0;
    while (i < n) {
        if (i == n - 1) {
            /* Last eigenvalue - already extracted */
            i++;
        } else {
            /* Check if there's a significant subdiagonal element indicating a 2x2 block */
            double sub_diag = fabs(H[MAT_IDX(i + 1, i, n)]);
            double diag_scale = fabs(H[MAT_IDX(i, i, n)]) + fabs(H[MAT_IDX(i + 1, i + 1, n)]);
            
            if (sub_diag > 1e-10 * diag_scale && sub_diag > 1e-15) {
                /* This is a 2x2 block - recompute eigenvalues */
                eig_2x2(H[MAT_IDX(i, i, n)], H[MAT_IDX(i, i + 1, n)],
                        H[MAT_IDX(i + 1, i, n)], H[MAT_IDX(i + 1, i + 1, n)],
                        &eig_re[i], &eig_im[i], &eig_re[i + 1], &eig_im[i + 1]);
                i += 2;
            } else {
                /* Already a 1x1 block */
                i++;
            }
        }
    }
    
#ifdef DEBUG_PC_CMD
    printf("  QR iterations: %u\n", iter);
    printf("  Final H matrix:\n");
    for (i = 0; i < n; i++) {
        printf("    Row %u:", i);
        for (uint16_t j = 0; j < n; j++) {
            printf(" %12.6e", H[MAT_IDX(i, j, n)]);
        }
        printf("\n");
    }
#endif
    
    return VF_MATH_SUCCESS;
}

/*============================================================================
 * Transfer function evaluation
 *============================================================================*/

static vf_complex_t vf_eval_H(
    double c_H0,
    const double *c_Ho,
    const double *c_Hr,
    const vf_complex_t *c_Hc,
    double w,
    const double *poles_r,
    const vf_complex_t *poles_c,
    uint16_t no,
    uint16_t nr,
    uint16_t nc,
    double Ts)
{
    vf_complex_t result = vf_cplx(c_H0, 0.0);
    vf_complex_t z = vf_z_of_w(w, Ts);
    vf_complex_t z_inv = vf_z_inv_unit(z);
    uint16_t i;
    
    /* FIR terms: sum c_Ho[i] * z^{-i} */
    vf_complex_t z_pow = z_inv;
    for (i = 0; i < no; i++) {
        result = vf_cplx_add(result, vf_cplx_scale(z_pow, c_Ho[i]));
        z_pow = vf_cplx_mul(z_pow, z_inv);
    }
    
    /* Real pole terms */
    for (i = 0; i < nr; i++) {
        vf_complex_t phi = phi_real_pole(w, poles_r[i], Ts);
        result = vf_cplx_add(result, vf_cplx_scale(phi, c_Hr[i]));
    }
    
    /* Complex pole terms */
    for (i = 0; i < nc; i++) {
        vf_complex_t phi = phi_cplx_pole(w, poles_c[i], Ts);
        result = vf_cplx_add(result, vf_cplx_mul(phi, c_Hc[i]));
    }
    
    return result;
}

/*============================================================================
 * Build b_w vector for pole relocation
 *============================================================================*/

static void build_b_w(double *b_w, uint16_t nr, uint16_t nc)
{
    uint16_t i, k;
    uint16_t idx = 0;
    
    /* Real poles: coefficient 1 */
    for (i = 0; i < nr; i++) {
        b_w[idx++] = 1.0;
    }
    
    /* Complex poles: [2, 0] pattern for each pair */
    for (k = 0; k < nc / 2; k++) {
        b_w[idx++] = 2.0;
        b_w[idx++] = 0.0;
    }
}

/*============================================================================
 * Pole classification and conjugate pairing
 *============================================================================*/

static bool is_near_real(double re, double im)
{
    double scale = 1.0 + fabs(re);
    return fabs(im) <= CPLX_THRESH * scale;
}

static void classify_and_pair_poles(
    const double *eig_re,
    const double *eig_im,
    uint16_t n_total,
    double *poles_r,
    uint16_t *nr,
    vf_complex_t *poles_c,
    uint16_t *nc)
{
    uint16_t i, j;
    double comp_re[VF_MAX_POLES];
    double comp_im[VF_MAX_POLES];
    uint16_t comp_count = 0;
    uint16_t real_count = 0;

    for (i = 0; i < n_total; i++) {
        if (is_near_real(eig_re[i], eig_im[i])) {
            poles_r[real_count++] = eig_re[i];
        } else {
            comp_re[comp_count] = eig_re[i];
            comp_im[comp_count] = eig_im[i];
            comp_count++;
        }
    }

    /* Ensure even number of complex poles by moving smallest imag to real */
    if (comp_count % 2 != 0) {
        uint16_t idx_min = 0;
        double min_im = fabs(comp_im[0]);
        for (i = 1; i < comp_count; i++) {
            double im_abs = fabs(comp_im[i]);
            if (im_abs < min_im) {
                min_im = im_abs;
                idx_min = i;
            }
        }
        poles_r[real_count++] = comp_re[idx_min];
        for (i = idx_min + 1; i < comp_count; i++) {
            comp_re[i - 1] = comp_re[i];
            comp_im[i - 1] = comp_im[i];
        }
        comp_count--;
    }

    /* Pair complex poles into conjugate pairs and enforce ordering */
    uint8_t used[VF_MAX_POLES] = {0};
    uint16_t n_pairs = comp_count / 2;
    uint16_t pair_idx = 0;
    for (i = 0; i < comp_count; i++) {
        if (used[i]) continue;
        uint16_t best_j = i + 1;
        double best_score = DBL_MAX;
        for (j = i + 1; j < comp_count; j++) {
            if (used[j]) continue;
            double score = fabs(comp_re[i] - comp_re[j]) + fabs(comp_im[i] + comp_im[j]);
            if (score < best_score) {
                best_score = score;
                best_j = j;
            }
        }
        used[i] = 1;
        used[best_j] = 1;

        double re_avg = 0.5 * (comp_re[i] + comp_re[best_j]);
        double im_avg = 0.5 * (comp_im[i] - comp_im[best_j]);
        if (im_avg < 0.0) im_avg = -im_avg;

        poles_c[pair_idx] = vf_cplx(re_avg, im_avg);
        poles_c[pair_idx + n_pairs] = vf_cplx(re_avg, -im_avg);
        pair_idx++;
    }

    *nr = real_count;
    *nc = (uint16_t)(2U * pair_idx);
}

#ifdef DEBUG_PC_CMD
static void print_matrix(
    const char *name,
    const double *A,
    uint32_t rows,
    uint32_t cols
)
{
    if (name)
        printf("%s [%ux%u]:\n", name, rows, cols);

    for (uint32_t i = 0; i < rows; i++)
    {
        printf("  %2u |", i);
        for (uint32_t j = 0; j < cols; j++)
        {
            printf(" %14.6e", A[i * cols + j]);
        }
        printf("\n");
    }
    printf("\n");
}
#endif

/*============================================================================
 * Main Vector Fitting function
 *============================================================================*/

/** @brief Run vector fitting on magnitude/phase data in the Z-domain. */
vf_status vf_fir_zd_vf(
    const double *w,
    const double *mag,
    const double *phase,
    uint16_t N,
    vf_config_t *cfg,
    double *residues,
    double *poles_r,
    vf_complex_t *poles_c,
    vf_workspace_t *ws,
    vf_result_t *result)
{
    uint16_t nr = cfg->nr;
    uint16_t nc = cfg->nc;
    uint16_t no = cfg->no;
    double Ts = cfg->Ts;
    uint16_t iter;
    uint16_t i, j, k;
    vf_status status;
    
    /* Initialize result */
    result->success = false;
    result->calc_nr = nr;
    result->calc_nc = nc;
    result->calc_no = no;
    result->iterations = 0;
    result->mse_err = 0.0;
    result->w_err = 0.0;
    
    /* Validate inputs */
    if (N > VF_MAX_FREQ_POINTS) return VF_MATH_SIZE_MISMATCH;
    if (nr + nc > VF_MAX_POLES) return VF_MATH_SIZE_MISMATCH;
    if (no > VF_MAX_FIR_ORDER) return VF_MATH_SIZE_MISMATCH;
    
    /* Working arrays */
    vf_complex_t *V_H = ws->V_H_data;
    vf_complex_t *z = ws->z_data;
#ifdef DEBUG_PC_CMD
    printf("\n");
#endif
    /* ============ Convert mag/phase to complex frequency response ============ */
    for (i = 0; i < N; i++) {
        /* H_raw = mag * exp(j*phase) */
        vf_complex_t H_raw = vf_cplx_scale(vf_cplx_expj(phase[i]), mag[i]);
        V_H[i] = H_raw;
        
        /* z = exp(j*w*Ts) */
        z[i] = vf_z_of_w(w[i], Ts);
#ifdef DEBUG_PC_CMD
        printf("%2u: V_H.Re=%14.6e  V_H.Im=%14.6e  z.Re=%14.6e  z.Im=%14.6e\n",
               i, V_H[i].re, V_H[i].im, z[i].re, z[i].im);
#endif
    }
    
    /* ============ Initialize poles ============ */
    double alpha = 0.01;
#ifdef DEBUG_PC_CMD
    printf("\n");
#endif
    /* Real poles: exp(-alpha) - same as MATLAB */
    for (i = 0; i < nr; i++) {
        poles_r[i] = vf_real_exp(-alpha);
#ifdef DEBUG_PC_CMD
        printf("%2u: poles_r=%14.6e\n",
               i, poles_r[i]);
#endif
    }
    
    /* Complex poles */
    if (nc > 0) {
        vf_init_complex_conj_poles_z(poles_c, nc, w, N, Ts, alpha);
#ifdef DEBUG_PC_CMD
        printf("\n");
        for (i = 0; i < nc; i++) {
        printf("%2u: poles_c.Re=%14.6e  poles_c.Im=%14.6e\n",
               i, poles_c[i].re, poles_c[i].im);
        }
#endif
    }
    
    /* ============ Iterative fitting loop ============ */
    uint16_t n_total = nr + nc;
    uint16_t n_cols_phi0 = 1 + no + n_total;
    uint16_t n_rows = 2 * N;  /* Stacked real/imag */
    uint16_t n_cols_A = n_cols_phi0 + n_total;
    
    /* Pre-allocate arrays for coefficients */
    double *coefs_wr = &ws->coefs_data[0];
    double *coefs_wc = &ws->coefs_data[nr];
    double *coefs_w = ws->coefs_data;
    double *c_rw = ws->tmpB_data;
    
    for (iter = 1; iter <= cfg->iter_max; iter++) {
        result->iterations = iter;
        
        /* ======== Build PHI matrices ======== */
        
        /* PHI_r for real poles */
        double *PHI_r_re = ws->PHI_r_data;
        double *PHI_r_im = &ws->PHI_r_data[N * nr];
        
        if (nr > 0) {
#ifdef DEBUG_PC_CMD
            printf("\n");
#endif
            for (i = 0; i < N; i++) {
                for (j = 0; j < nr; j++) {
                    vf_complex_t phi = phi_real_pole(w[i], poles_r[j], Ts);
                    PHI_r_re[i * nr + j] = phi.re;
                    PHI_r_im[i * nr + j] = phi.im;
                }
            }
#ifdef DEBUG_PC_CMD
            print_matrix("PHI_r.Re", PHI_r_re, N, nr);
            print_matrix("PHI_r.Im", PHI_r_im, N, nr);
#endif

        }
        
        /* PHI_c for complex poles */
        double *PHI_c_re = ws->PHI_c_data;
        double *PHI_c_im = &ws->PHI_c_data[N * nc];
        
        if (nc > 0) {
#ifdef DEBUG_PC_CMD
            printf("\nComplex poles (before PHI_c):\n");
            for (i = 0; i < nc; i++) {
                printf("  poles_c[%u] = %14.6e + %14.6e*i\n", i, poles_c[i].re, poles_c[i].im);
            }
            printf("First freq w[0] = %14.6e, Ts = %14.6e\n", w[0], Ts);
            printf("z = exp(j*w*Ts) at w[0]: re=%14.6e, im=%14.6e\n", 
                   cos(w[0]*Ts), sin(w[0]*Ts));
            printf("\n");
#endif
            vf_build_phi_c(PHI_c_re, PHI_c_im, w, poles_c, Ts, N, nc);
#ifdef DEBUG_PC_CMD
            print_matrix("PHI_c.Re", PHI_c_re, N, nc);
            print_matrix("PHI_c.Im", PHI_c_im, N, nc);
#endif
        }
        
        /* PHI_o for FIR terms: z^{-k} */
        double *PHI_o_re = ws->PHI_o_data;
        double *PHI_o_im = &ws->PHI_o_data[N * no];
        
        if (no > 0) {
#ifdef DEBUG_PC_CMD
            printf("\n");
#endif
          for (i = 0; i < N; i++) {
              vf_complex_t z_inv_pow = vf_z_inv_unit(z[i]);
              vf_complex_t z_pow = z_inv_pow;
              for (k = 0; k < no; k++) {
                  PHI_o_re[i * no + k] = z_pow.re;
                  PHI_o_im[i * no + k] = z_pow.im;
                  z_pow = vf_cplx_mul(z_pow, z_inv_pow);
              }
          }
#ifdef DEBUG_PC_CMD
            print_matrix("PHI_o.Re", PHI_o_re, N, no);
            print_matrix("PHI_o.Im", PHI_o_im, N, no);
#endif
        }
        
        /* ======== Build system matrix A ======== */
        /* A = [ real(PHI_0), -real(D_H * PHI_1);
         *       imag(PHI_0), -imag(D_H * PHI_1) ]
         * 
         * PHI_0 = [1, PHI_o, PHI_r, PHI_c]
         * PHI_1 = [PHI_r, PHI_c]
         */
        
        double *A = ws->A_data;
        double *rhs = ws->rhs_data;
        
        /* Clear A */
        vf_memset(A, 0, n_rows * n_cols_A * sizeof(double));
        
        for (i = 0; i < N; i++) {
            uint16_t row_re = i;
            uint16_t row_im = i + N;
            uint16_t col = 0;
            
            /* Column 0: ones (real part) */
            A[MAT_IDX(row_re, col, n_cols_A)] = 1.0;
            A[MAT_IDX(row_im, col, n_cols_A)] = 0.0;
            col++;
            
            /* PHI_o columns */
            for (k = 0; k < no; k++) {
                A[MAT_IDX(row_re, col, n_cols_A)] = PHI_o_re[i * no + k];
                A[MAT_IDX(row_im, col, n_cols_A)] = PHI_o_im[i * no + k];
                col++;
            }
            
            /* PHI_r columns */
            for (j = 0; j < nr; j++) {
                A[MAT_IDX(row_re, col, n_cols_A)] = PHI_r_re[i * nr + j];
                A[MAT_IDX(row_im, col, n_cols_A)] = PHI_r_im[i * nr + j];
                col++;
            }
            
            /* PHI_c columns */
            for (j = 0; j < nc; j++) {
                A[MAT_IDX(row_re, col, n_cols_A)] = PHI_c_re[i * nc + j];
                A[MAT_IDX(row_im, col, n_cols_A)] = PHI_c_im[i * nc + j];
                col++;
            }
            
            /* -D_H * PHI_1 columns */
            /* D_H is diagonal with V_H values */
            /* PHI_1 = [PHI_r, PHI_c] */
            
            /* -real(D_H * PHI_r) and -imag(D_H * PHI_r) */
            for (j = 0; j < nr; j++) {
                vf_complex_t dh_phi = vf_cplx_mul(V_H[i], 
                    vf_cplx(PHI_r_re[i * nr + j], PHI_r_im[i * nr + j]));
                A[MAT_IDX(row_re, col, n_cols_A)] = -dh_phi.re;
                A[MAT_IDX(row_im, col, n_cols_A)] = -dh_phi.im;
                col++;
            }
            
            /* -real(D_H * PHI_c) and -imag(D_H * PHI_c) */
            for (j = 0; j < nc; j++) {
                vf_complex_t dh_phi = vf_cplx_mul(V_H[i],
                    vf_cplx(PHI_c_re[i * nc + j], PHI_c_im[i * nc + j]));
                A[MAT_IDX(row_re, col, n_cols_A)] = -dh_phi.re;
                A[MAT_IDX(row_im, col, n_cols_A)] = -dh_phi.im;
                col++;
            }
            
            /* RHS: [real(V_H); imag(V_H)] */
            rhs[row_re] = V_H[i].re;
            rhs[row_im] = V_H[i].im;
        }
        
#ifdef DEBUG_PC_CMD
            printf("\n");
            printf("A=[re(PHI_0), -re(D_H*PHI_1)]\n");
            print_matrix("  [im(PHI_0), -im(D_H*PHI_1)] = ", A, n_rows, n_cols_A);
#endif



        /* ======== Solve least squares ======== */
        status = vf_solve_least_squares(A, rhs, c_rw, n_rows, n_cols_A, ws);
        
        if (status != VF_MATH_SUCCESS) {
            return status;
        }
        
        /* Check for NaN */
        bool has_nan = false;
        for (i = 0; i < n_cols_A; i++) {
            if (isnan(c_rw[i]) || isinf(c_rw[i])) {
                has_nan = true;
                break;
            }
        }
        if (has_nan) {
            return VF_MATH_NANINF;
        }
#ifdef DEBUG_PC_CMD
            printf("\n");
            print_matrix("  c_rw = ", c_rw, n_cols_A, 1);
#endif
        
        /* ======== Extract coefficients ======== */
        /* coefs_wr: coefficients for real pole weight function */
        /* coefs_wc: coefficients for complex pole weight function */
        
        uint16_t idx_wr = n_cols_phi0;
        uint16_t idx_wc = n_cols_phi0 + nr;
        
        for (j = 0; j < nr; j++) {
            coefs_wr[j] = c_rw[idx_wr + j];
        }
        for (j = 0; j < nc; j++) {
            coefs_wc[j] = c_rw[idx_wc + j];
        }
        
        /* ======== Compute w_vec and convergence (BEFORE pole relocation) ======== */
        /* w_vec = 1 + PHI_r*coefs_wr + PHI_c*coefs_wc */
        /* Use stored PHI matrices which were built with current (old) poles */
        double w_err = 0.0;
        for (i = 0; i < N; i++) {
            vf_complex_t w_val = vf_cplx(1.0, 0.0);
            
            /* PHI_r contribution */
            for (j = 0; j < nr; j++) {
                vf_complex_t phi = vf_cplx(PHI_r_re[i * nr + j], PHI_r_im[i * nr + j]);
                w_val = vf_cplx_add(w_val, vf_cplx_scale(phi, coefs_wr[j]));
            }
            
            /* PHI_c contribution (real-valued representation) */
            for (j = 0; j < nc; j++) {
                vf_complex_t phi = vf_cplx(PHI_c_re[i * nc + j], PHI_c_im[i * nc + j]);
                w_val = vf_cplx_add(w_val, vf_cplx_scale(phi, coefs_wc[j]));
            }
            
            double err_i = vf_cplx_abs(vf_cplx_sub(w_val, vf_cplx(1.0, 0.0)));
            w_err += err_i * err_i;
        }
        w_err = sqrt(w_err / (double)N);
        result->w_err = w_err;
        
        /* ======== Pole relocation via eigenvalue computation ======== */
        /* Build matrix A_eig - b_w * coefs_w^T */
        
        double *A_eig = ws->eig_A_data;
        double b_w_vec[VF_MAX_POLES] = {0.0};
        double eig_re[VF_MAX_POLES];
        double eig_im[VF_MAX_POLES];
        
        /* Build A matrix */
        vf_build_matrix_A(A_eig, poles_r, poles_c, nr, nc);
        
#ifdef DEBUG_PC_CMD
            printf("\n");
            print_matrix("  A_eig = ", A_eig, nr+nc, nr+nc);
#endif

        /* Build b_w vector */
        build_b_w(b_w_vec, nr, nc);
        
#ifdef DEBUG_PC_CMD
            printf("\n");
            print_matrix("  b_w_vec = ", b_w_vec, nr+nc, 1);
#endif

        /* Combine coefs_w = [coefs_wr; coefs_wc] */
        for (j = 0; j < nr; j++) {
            coefs_w[j] = coefs_wr[j];
        }
        for (j = 0; j < nc; j++) {
            coefs_w[nr + j] = coefs_wc[j];
        }
        
#ifdef DEBUG_PC_CMD
            printf("\n");
            print_matrix("  coefs_w = ", coefs_w, nr+nc, 1);
#endif

        /* A_eig = A - b_w * coefs_w^T */
        for (i = 0; i < n_total; i++) {
            for (j = 0; j < n_total; j++) {
                A_eig[MAT_IDX(i, j, n_total)] -= b_w_vec[i] * coefs_w[j];
            }
        }
        
#ifdef DEBUG_PC_CMD
            printf("\n");
            print_matrix("  A_eig = ", A_eig, nr+nc, nr+nc);
#endif

        /* Compute eigenvalues */
        status = vf_compute_eigenvalues(A_eig, eig_re, eig_im, n_total, ws);

#ifdef DEBUG_PC_CMD
            printf("\n");
            print_matrix(" eig_re = ", eig_re, n_total, 1);
            printf("\n");
            print_matrix(" eig_im = ", eig_im, n_total, 1);
#endif

        if (status != VF_MATH_SUCCESS) {
            return status;
        }
        
        /* ======== Enforce stability and classify poles ======== */
        if (cfg->enforce_poles_stab) {
            for (i = 0; i < n_total; i++) {
                double abs_p = sqrt(eig_re[i] * eig_re[i] + eig_im[i] * eig_im[i]);
                if (abs_p >= 1.0) {
                    /* Reflect inside unit circle: p_new = 1/conj(p) */
                    double abs2 = eig_re[i] * eig_re[i] + eig_im[i] * eig_im[i];
                    eig_re[i] = eig_re[i] / abs2;
                    eig_im[i] = -eig_im[i] / abs2;
                }
            }
        }
        
        /* Classify poles and enforce conjugate pairing/order */
        uint16_t new_nr = 0;
        uint16_t new_nc = 0;
        double new_poles_r[VF_MAX_POLES];
        vf_complex_t new_poles_c[VF_MAX_POLES];
        classify_and_pair_poles(eig_re, eig_im, n_total,
                                new_poles_r, &new_nr,
                                new_poles_c, &new_nc);

        /* Update poles */
        nr = new_nr;
        nc = new_nc;
        n_total = nr + nc;
        
        /* Recalculate matrix dimensions and pointer offsets for new pole counts */
        n_cols_phi0 = 1 + no + n_total;
        n_cols_A = n_cols_phi0 + n_total;
        coefs_wc = &ws->coefs_data[nr];
        
        for (i = 0; i < nr; i++) {
            poles_r[i] = new_poles_r[i];
        }
        for (i = 0; i < nc; i++) {
            poles_c[i] = new_poles_c[i];
        }
        
        result->calc_nr = nr;
        result->calc_nc = nc;
        
        /* Check max order constraint */
        if (n_total > cfg->maxorder) {
            return VF_MATH_SIZE_MISMATCH;
        }
        
#ifdef DEBUG_PC_CMD
            printf("\n");
            printf("  w_err[%2u] = %14.6e", iter, w_err);
#endif

        /* Check weight function convergence (w_err was computed before pole relocation) */
        if (w_err > cfg->epsilon_w) {
            continue;  /* Not converged, continue iteration */
        }
        
        /* ======== Solve for final residues ======== */
        /* Rebuild PHI_0 with new poles and solve for residues */
        
        n_cols_phi0 = 1 + no + nr + nc;
        vf_memset(A, 0, n_rows * n_cols_phi0 * sizeof(double));
        
        /* Rebuild PHI matrices with updated poles */
        if (nr > 0) {
            for (i = 0; i < N; i++) {
                for (j = 0; j < nr; j++) {
                    vf_complex_t phi = phi_real_pole(w[i], poles_r[j], Ts);
                    PHI_r_re[i * nr + j] = phi.re;
                    PHI_r_im[i * nr + j] = phi.im;
                }
            }
        }
        
        if (nc > 0) {
            vf_build_phi_c(PHI_c_re, PHI_c_im, w, poles_c, Ts, N, nc);
        }
        
        /* Build PHI_0 matrix for residue calculation */
        for (i = 0; i < N; i++) {
            uint16_t row_re = i;
            uint16_t row_im = i + N;
            uint16_t col = 0;
            
            /* Column 0: ones */
            A[MAT_IDX(row_re, col, n_cols_phi0)] = 1.0;
            A[MAT_IDX(row_im, col, n_cols_phi0)] = 0.0;
            col++;
            
            /* PHI_o columns */
            for (k = 0; k < no; k++) {
                A[MAT_IDX(row_re, col, n_cols_phi0)] = PHI_o_re[i * no + k];
                A[MAT_IDX(row_im, col, n_cols_phi0)] = PHI_o_im[i * no + k];
                col++;
            }
            
            /* PHI_r columns */
            for (j = 0; j < nr; j++) {
                A[MAT_IDX(row_re, col, n_cols_phi0)] = PHI_r_re[i * nr + j];
                A[MAT_IDX(row_im, col, n_cols_phi0)] = PHI_r_im[i * nr + j];
                col++;
            }
            
            /* PHI_c columns */
            for (j = 0; j < nc; j++) {
                A[MAT_IDX(row_re, col, n_cols_phi0)] = PHI_c_re[i * nc + j];
                A[MAT_IDX(row_im, col, n_cols_phi0)] = PHI_c_im[i * nc + j];
                col++;
            }
            
            /* RHS: [real(V_H); imag(V_H)] */
            rhs[row_re] = V_H[i].re;
            rhs[row_im] = V_H[i].im;
        }
        
        /* Solve for residues */
        double *c_H = ws->coefs_data;
        status = vf_solve_least_squares(A, rhs, c_H, n_rows, n_cols_phi0, ws);
        
        if (status != VF_MATH_SUCCESS) {
            return status;
        }
        
        /* ======== Extract residues ======== */
        /* Format: [c_H0, c_Ho[1..no], c_Hr[1..nr],
         *          re(r1), im(r1), ..., re(rP), im(rP),
         *          re(r1), -im(r1), ..., re(rP), -im(rP)]
         * where P = nc/2 conjugate pairs.
         * Total: 1 + no + nr + 2*nc entries */
        
        uint16_t res_idx = 0;
        
        /* c_H0 */
        residues[res_idx++] = c_H[0];
        
        /* c_Ho */
        for (k = 0; k < no; k++) {
            residues[res_idx++] = c_H[1 + k];
        }
        
        /* c_Hr */
        for (j = 0; j < nr; j++) {
            residues[res_idx++] = c_H[1 + no + j];
        }
        
        /* c_Hc: store as (re, im) pairs for each complex pole.
         * Poles are ordered [p1, p2, ..., conj(p1), conj(p2), ...],
         * so residues follow the same split-half layout. */
        {
            uint16_t n_pairs = nc / 2;
            for (k = 0; k < n_pairs; k++) {
                double c_re = c_H[1 + no + nr + 2 * k];
                double c_im = c_H[1 + no + nr + 2 * k + 1];
                residues[res_idx++] = c_re;
                residues[res_idx++] = c_im;
            }
            for (k = 0; k < n_pairs; k++) {
                double c_re = c_H[1 + no + nr + 2 * k];
                double c_im = c_H[1 + no + nr + 2 * k + 1];
                residues[res_idx++] = c_re;
                residues[res_idx++] = -c_im;
            }
        }
        
        /* ======== Compute MSE error ======== */
        double mse_err = 0.0;
        double c_H0 = c_H[0];
        double *c_Ho = &c_H[1];
        double *c_Hr = &c_H[1 + no];
        vf_complex_t* ext_H_fit = ws->new_V_H_data;
        /* Convert c_Hc to complex form for evaluation */
        vf_complex_t c_Hc_cplx[VF_MAX_POLES];
        for (k = 0; k < nc / 2; k++) {
            double re = c_H[1 + no + nr + 2 * k];
            double im = c_H[1 + no + nr + 2 * k + 1];
            c_Hc_cplx[2 * k] = vf_cplx(re, im);
            c_Hc_cplx[2 * k + 1] = vf_cplx(re, -im);  /* conjugate */
        }
        
        for (i = 0; i < N; i++) {
            vf_complex_t H_fit = vf_eval_H(c_H0, c_Ho, c_Hr, c_Hc_cplx,
                                          w[i], poles_r, poles_c, no, nr, nc, Ts);
            ext_H_fit[i] = H_fit;
            vf_complex_t err = vf_cplx_sub(V_H[i], H_fit);
            mse_err += vf_cplx_abs2(err);
        }
        mse_err = sqrt(mse_err / (double)N);

#ifdef DEBUG_PC_CMD
            printf("\n");
            printf("  mse_err[%2u] = %14.6e", iter, mse_err);
#endif

        result->mse_err = mse_err;
        
        /* Check convergence */
        if (mse_err < cfg->epsilon_H) {
#ifdef DEBUG_PC_CMD
            printf("\n");
            for (int i = 0; i < N; i++) {
            printf("%2u:  H_fit.Re=%14.6e   H_fit.Im=%14.6e\n", i, ext_H_fit[i].re, ext_H_fit[i].im);
            }
#endif
            result->success = true;
            return VF_MATH_SUCCESS;
        }
    }
    
    /* Maximum iterations reached */
    result->success = false;
    return VF_MATH_SUCCESS;
}
