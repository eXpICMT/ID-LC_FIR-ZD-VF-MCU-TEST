/**
 * @file fir-zd-vf.h
 * @brief Z-domain real-valued vector fitting API and data structures.
 */
/*
 * fir-zd-vf.h
 *
 * Real-valued Vector Fitting algorithm (Z-domain)
 * C implementation using double precision
 *
 * Created on: Dec 12, 2025
 * Author: expicmt
 *
 *  * Implements:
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

#ifndef FIR_ZD_VF_H_
#define FIR_ZD_VF_H_

#include <stdint.h>
#include <stdbool.h>
#include <stddef.h>
#include <math.h>

#ifdef __cplusplus
extern "C" {
#endif

/*============================================================================
 * Status codes (replacing arm_status)
 *============================================================================*/

/** @brief Status codes returned by vector fitting routines. */
typedef enum {
    VF_MATH_SUCCESS = 0,
    VF_MATH_ARGUMENT_ERROR = -1,
    VF_MATH_SIZE_MISMATCH = -2,
    VF_MATH_NANINF = -3,
    VF_MATH_SINGULAR = -4
} vf_status;

/*============================================================================
 * User Constants
 *============================================================================*/

#define CONVERGENCE_THRESHOLD_WEIGHT_FUNCTION   (1e-8)
#define CONVERGENCE_THRESHOLD_MSE_FUNCTION      (1e-3)
#define MAXIMUM_ITERATION_NUMBER                (100)
#define ENFORCE_POLES_STABILITY                 (true)

/*============================================================================
 * Constants
 *============================================================================*/

#ifndef M_PI
#define M_PI 3.14159265358979323846
#endif

/* Maximum dimensions - adjust based on your application */
#define VF_MAX_FREQ_POINTS   40     /* Maximum number of frequency points */
#define VF_MAX_POLES         10     /* Maximum total poles (nr + nc) */
#define VF_MAX_FIR_ORDER     5     /* Maximum FIR order (no) */
#define VF_MAX_MATRIX_DIM    (2 * VF_MAX_FREQ_POINTS)  /* For stacked real/imag */

/*============================================================================
 * Complex number structure
 *============================================================================*/

/** @brief Complex number representation (double precision). */
typedef struct {
    double re;   /* Real part */
    double im;   /* Imaginary part */
} vf_complex_t;

/*============================================================================
 * Vector Fitting configuration structure
 *============================================================================*/

/** @brief Vector fitting configuration parameters. */
typedef struct {
    double      Ts;                 /* Sampling period */
    uint16_t    no;                 /* FIR order (number of z^{-k} terms) */
    uint16_t    nr;                 /* Number of real poles */
    uint16_t    nc;                 /* Number of complex poles (must be even) */
    double      epsilon_w;          /* Convergence threshold for weight function */
    double      epsilon_H;          /* Convergence threshold for MSE */
    uint16_t    iter_max;           /* Maximum iterations */
    bool        enforce_poles_stab; /* Enforce pole stability (|p| < 1) */
    uint16_t    maxorder;           /* Maximum total order allowed */
} vf_config_t;

/*============================================================================
 * Vector Fitting result structure
 *============================================================================*/

/** @brief Result summary for a vector fitting run. */
typedef struct {
    bool        success;            /* True if converged successfully */
    uint16_t    calc_nr;            /* Calculated number of real poles */
    uint16_t    calc_nc;            /* Calculated number of complex poles */
    uint16_t    calc_no;            /* Calculated FIR order */
    uint16_t    iterations;         /* Number of iterations performed */
    double      mse_err;            /* Final mean square error */
    double      w_err;              /* Final weight function error */
} vf_result_t;

/*============================================================================
 * Working memory structure (pre-allocated buffers)
 *============================================================================*/

/** @brief Pre-allocated workspace buffers for vector fitting. */
typedef struct {
    /* PHI matrices - using row-major storage */
    double PHI_0_data[VF_MAX_MATRIX_DIM * (1 + VF_MAX_FIR_ORDER + VF_MAX_POLES)];
    double PHI_1_data[VF_MAX_MATRIX_DIM * VF_MAX_POLES];
    double PHI_r_data[VF_MAX_MATRIX_DIM * VF_MAX_POLES];
    double PHI_c_data[VF_MAX_MATRIX_DIM * VF_MAX_POLES];
    double PHI_o_data[VF_MAX_MATRIX_DIM * VF_MAX_FIR_ORDER];
    
    /* System matrices for least squares */
    double A_data[VF_MAX_MATRIX_DIM * (1 + VF_MAX_FIR_ORDER + 2 * VF_MAX_POLES)];
    double rhs_data[VF_MAX_MATRIX_DIM];
    double coefs_data[1 + VF_MAX_FIR_ORDER + 2 * VF_MAX_POLES];
    
    /* QR decomposition with column pivoting (QRPT) workspace */
    double Q_data[VF_MAX_MATRIX_DIM * VF_MAX_MATRIX_DIM];
    double R_data[VF_MAX_MATRIX_DIM * (1 + VF_MAX_FIR_ORDER + 2 * VF_MAX_POLES)];
    double tau_data[1 + VF_MAX_FIR_ORDER + 2 * VF_MAX_POLES];
    double col_norms[1 + VF_MAX_FIR_ORDER + 2 * VF_MAX_POLES];  /* Column norms for pivoting */
    uint16_t  perm_data[1 + VF_MAX_FIR_ORDER + 2 * VF_MAX_POLES];  /* Permutation array */
    double tmpA_data[VF_MAX_MATRIX_DIM];
    double tmpB_data[1 + VF_MAX_FIR_ORDER + 2 * VF_MAX_POLES];
    
    /* Eigenvalue computation workspace */
    double eig_A_data[VF_MAX_POLES * VF_MAX_POLES];
    double eig_work_data[VF_MAX_POLES * VF_MAX_POLES];
    
    /* Temporary complex arrays */
    vf_complex_t z_data[VF_MAX_FREQ_POINTS];
    vf_complex_t V_H_data[VF_MAX_FREQ_POINTS];
    vf_complex_t w_vec_data[VF_MAX_FREQ_POINTS];
    vf_complex_t new_V_H_data[VF_MAX_FREQ_POINTS];
    
} vf_workspace_t;

/*============================================================================
 * Real and Complex arithmetic functions (inline)
 *============================================================================*/

static inline double vf_fabs(double x)
{
    return fabs(x);
}

static inline double vf_real_exp(double x) {
    return exp(x);
}

static inline double vf_sqrt(double x) {
    return sqrt(x);
}

static inline vf_complex_t vf_cplx(double re, double im) {
    vf_complex_t c = {re, im};
    return c;
}

static inline vf_complex_t vf_cplx_add(vf_complex_t a, vf_complex_t b) {
    return vf_cplx(a.re + b.re, a.im + b.im);
}

static inline vf_complex_t vf_cplx_sub(vf_complex_t a, vf_complex_t b) {
    return vf_cplx(a.re - b.re, a.im - b.im);
}

static inline vf_complex_t vf_cplx_mul(vf_complex_t a, vf_complex_t b) {
    double real_part = a.re * b.re - a.im * b.im;
    double imag_part = a.re * b.im + a.im * b.re;
    return vf_cplx(real_part, imag_part);
}

static inline vf_complex_t vf_cplx_div(vf_complex_t a, vf_complex_t b)
{
    double denom = b.re * b.re + b.im * b.im;

    if (denom < 1e-300) {
        return vf_cplx(0.0, 0.0);
    }

    double inv_denom = 1.0 / denom;

    return vf_cplx(
        (a.re * b.re + a.im * b.im) * inv_denom,
        (a.im * b.re - a.re * b.im) * inv_denom
    );
}

static inline vf_complex_t vf_cplx_scale(vf_complex_t a, double s) {
    return vf_cplx(a.re * s, a.im * s);
}

static inline vf_complex_t vf_cplx_conj(vf_complex_t a) {
    return vf_cplx(a.re, -a.im);
}

static inline double vf_cplx_abs(vf_complex_t a) {
    return sqrt(a.re * a.re + a.im * a.im);
}

static inline double vf_cplx_abs2(vf_complex_t a) {
    return a.re * a.re + a.im * a.im;
}

static inline vf_complex_t vf_cplx_expj(double theta) {
    return vf_cplx(cos(theta), sin(theta));
}

/* z = exp(j*w*Ts) - convert frequency to Z-domain */
static inline vf_complex_t vf_z_of_w(double w, double Ts) {
    return vf_cplx_expj(w * Ts);
}

/* z^{-1} for unit circle (just conjugate) */
static inline vf_complex_t vf_z_inv_unit(vf_complex_t z) {
    return vf_cplx_conj(z);
}

/*============================================================================
 * Main API functions
 *============================================================================*/

/**
 * @brief Initialize Vector Fitting workspace
 * @param ws Pointer to workspace structure
 */
void vf_init_workspace(vf_workspace_t *ws);

/**
 * @brief Initialize default configuration
 * @param cfg Pointer to configuration structure
 * @param Ts  Sampling period
 * @param no  FIR order
 * @param nr  Number of real poles
 * @param nc  Number of complex poles
 */
void vf_init_config(vf_config_t *cfg, double Ts, uint16_t no, uint16_t nr, uint16_t nc);

/**
 * @brief Main Vector Fitting function (Z-domain)
 * 
 * @param w         Frequency vector [N x 1] (rad/s)
 * @param mag       Magnitude vector [N x 1] (phasor norm)
 * @param phase     Phase vector [N x 1] (radians)
 * @param N         Number of frequency points
 * @param cfg       Configuration parameters
 * @param residues  Output residue array [1 + no + nr + 2*nc] (preallocated)
 *                  Format: [c_H0, c_Ho[1..no], c_Hr[1..nr],
 *                           re(r1), im(r1), ..., re(rP), im(rP),
 *                           re(r1), -im(r1), ..., re(rP), -im(rP)]
 *                  where P = nc/2 conjugate pairs, matching poles_c order
 * @param poles_r   Output real pole array [nr] (preallocated)
 * @param poles_c   Output complex pole array [nc] in conjugate order:
 *                  [p1, p2, ..., conj(p1), conj(p2), ...]
 * @param ws        Workspace (preallocated)
 * @param result    Output result structure
 * @return          VF_MATH_SUCCESS on success
 */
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
    vf_result_t *result
);

#ifdef __cplusplus
}
#endif

#endif /* FIR_ZD_VF_H_ */
