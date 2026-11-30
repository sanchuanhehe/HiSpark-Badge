* Linearized U203 surrogate around regulation. Inject one AC volt into the opened
* voltage error summing node and measure the positive return ratio (feedback sign omitted).
* PI coefficients match regulators.inc. C210 is a separate local ESR branch.
.param w={6.283185307*f3eq} cref={p_c204+p_c205+module_cap}
Vinj error 0 dc 0 ac 1
Eprop prop 0 error 0 {1.8*w*cref}
Gint 0 integ error 0 {w*w*cref}
Cint integ 0 1
Rdc integ 0 1e10
Bcmd cmd 0 V=v(prop)+v(integ)
Rinner cmd io 1
Cinner io 0 0.45u
Gout 0 sys io 0 1
R202 sys fb {p_r202}
R204 fb 0 {p_r204}
R210 sys ff {p_r210}
C209 ff fb {p_c209*kff_c}
Rcout sys cbase {esr3}
Cout cbase 0 {(p_c204+p_c205)*cap_scale}
Rcextra sys cextra {esr3}
C210 cextra 0 {p_c210*cap_scale*c210_relative}
Rtrace sys mod {rtrace}
Rcm mod cm {esr3}
Cmod cm 0 {module_cap*cap_scale}
Ereturn ret 0 fb 0 {1+p_r202/p_r204}
