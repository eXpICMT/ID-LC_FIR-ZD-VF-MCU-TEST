# FIR-ZD-VF Guide

This project provides an identification algorithm for transfer functions (TF).

FIR-ZD-VF is an FIR-corrected $\mathcal{Z}$-domain data-driven TF vector fitting
technique. The algorithm is intended for embedded adaptive control systems,
in particular DC/DC converters.

An example input dataset from `W_u_d.csv` is shown below.

## Example input data (`W_u_d.csv`)

| Frequency, [Hz] | Magnitude, [linear] | Phase, [rad] |
| --- | --- | --- |
| 10.0 | 0.0688698760798432 | -0.00324580015378159 |
| 100.0 | 0.0771097086253839 | -0.035037969772307 |
| 200.0 | 0.12251670376853 | -0.100581751436054 |
| 300.0 | 1.0 | -1.41449280073266 |
| 400.0 | 0.0956690742762252 | -3.05698511063256 |
| 500.0 | 0.0397065888299639 | -3.1265391779103 |
| 1000.0 | 0.00730746457243785 | -3.21463528657582 |
| 2000.0 | 0.00182242346047775 | -3.30868491975216 |
| 2500.0 | 0.00125200054022792 | -3.34084827128299 |
| 5000.0 | 0.000450375299363853 | -3.42200325000096 |
| 10000.0 | 0.000251455014579323 | -3.39599483403362 |
| 12500.0 | 0.000224718038288968 | -3.36638776623778 |
| 25000.0 | 0.000190526303509198 | -3.2750746030281 |
| 50000.0 | 0.000181421879310104 | -3.21087826340104 |

The resulting TF from the algorithm has the following form:

$$
\begin{aligned}
H_{est.}(z=e^{j \omega T_s}) &= r_{0}
+ \sum_{n=1}^{N_{o}} r_{n}\, z^{-n}
+ \sum_{n=N_{o}+1}^{N_{o}+N_{r}}
    \frac{r_{n}}{1 - p_{\,n-N_{o}}\, z^{-1}} \\
&\quad + \sum_{n=N_{o}+N_{r}+1}^{N_{o}+N_{r}+N_{c}}
\left[
    \frac{r_{n}}{1 - p_{\,n-N_{o}}\, z^{-1}}
    + \frac{r_{n}^{*}}{1 - p_{\,n-N_{o}}^{*}\, z^{-1}}
\right],
\end{aligned}
$$

where $T_s$ is the sampling period [s], $\sum_{n=1}^{N_{o}} r_{n} \, z^{-n}$
is the FIR correction term, and $r_i$ are real and complex conjugate residues.
$N_o$, $N_r$, $N_c$ are the numbers of coefficients in the correction term,
partial fractions with negative real poles, and complex conjugate poles,
respectively.

This project can be launched on NUCLEO-G474RE board, which runs the FIR-ZD-VF algorithm
iteratively with $N_o = 0 \dots 2$ and $N_r, N_c = 0 \dots 10$. In
`fir-zd-vf.h`, the allowable MSE threshold for matching the measured TF is
defined. If no model meets the MSE threshold, the console prints the most
accurate model found by parameter search. The computed TF parameters are
stored in `vf_params_temp.m`, which is used by `compare_vf_result.m` to plot
Nyquist and Bode comparisons.

Users can adjust algorithm settings by modifying these macros in `fir-zd-vf.h`:

* `CONVERGENCE_THRESHOLD_WEIGHT_FUNCTION` - absolute error threshold for the weight function $W(z)$.

The weight function is:

$$
W(z) = 1 + \sum_{n=1}^{N_{r}} \frac{\sigma_{n}}{1 - p_{n} z^{-1}} + \sum_{n=N_{r}+1}^{N_{r}+N_{c}} \left[    \frac{\sigma_{n}}{1 - p_{n} z^{-1}}    + \frac{\sigma_{n}^{*}}{1 - p_{n}^{*} z^{-1}} \right]
$$

where $\sigma_n$ are real and complex conjugate residues. A detailed
description of $W(z)$ is provided in the paper (TPEL-RegAP-2025-12-4260).
* `CONVERGENCE_THRESHOLD_MSE_FUNCTION` - mean-square error threshold between
  the estimated and measured TF.
* `MAXIMUM_ITERATION_NUMBER` - maximum number of iterations.
* `ENFORCE_POLES_STABILITY` - post-processing flag to enforce TF stability.

This algorithm is part of the work described in the paper:

## A Discrete Data-Driven Transfer Function Identification Vector Fitting Technique with FIR Correction for DC-DC Converters

 * Manuscript ID      TPEL-RegAP-2025-12-4260
 * Submitted On       11 December 2025
 * IEEE Transactions on Power Delivery
 * Regular Paper