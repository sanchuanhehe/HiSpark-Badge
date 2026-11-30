* Average current-mode cascaded converters. Actual dividers and C209 close each loop.
* Compensator gains below are parametrized surrogates, NOT vendor silicon models.
.param c5nom={p_c201+p_c203} c3nom={p_c204+p_c205+module_cap}
.param w5={6.283185307*f5eq} w3={6.283185307*f3eq}
.param kp5={1.8*w5*c5nom} ki5={w5*w5*c5nom}
.param kp3={1.8*w3*c3nom} ki3={w3*w3*c3nom}
Bswitch reg_en 0 V=v(slide)*v(raw)
R201 reg_en 0 {p_r201}
R207 mid fb5 {p_r207*k5top}
R208 fb5 0 {p_r208*k5bot}
R202 sys fb3 {p_r202*k3top}
R204 fb3 0 {p_r204*k3bot}
R210 sys ff {p_r210*kff_r}
C209 ff fb3 {p_c209*kff_c}
R209 mid en3 {p_r209*rc_r}
C206 en3 0 {p_c206*rc_c}
* B.Cu-to-module lumped distribution; sense at the regulator and at the load.
Resr5 mid cap5 {esr5}
Cmid cap5 0 {c5nom*cap_scale}
Resr3 sys cap3 {esr3}
Cout cap3 0 {(p_c204+p_c205)*cap_scale}
Rextra sys cap_extra {esr3}
C210 cap_extra 0 {p_c210*cap_scale*c210_relative}
Rdist sys mod {rtrace}
Resrm mod capm {esr3}
Cmodule capm 0 {module_cap*cap_scale}
Rmid_bleed mid 0 1meg
Rsys_bleed sys 0 1meg
* Voltage range gate on raw marks the lower modelling boundary, not a measured UVLO.
Bena5 ena5 0 V=(v(reg_en)>1.0 ? 1 : 0)*min(1,max(0,(v(raw)-2.12)/0.08))
Sbuck one on3 en3 0 en_buck
.model en_buck sw(ron=0.01 roff=1e12 vt={en_trip-0.10} vh=0.10)
Ron3 on3 0 10k
Bena3 ena3 0 V=v(on3)*min(1,max(0,(v(mid)-2.25)/0.05))
* Linear reference ramps. Boost start limit 500 mA typ, duration is a sensitivity input.
Csoft5 ss5 0 1
Bsoft5 0 ss5 I=v(ena5)*max(0,min(1/tss5,(1-v(ss5))*1e6))-(1-v(ena5))*v(ss5)/5u
Csoft3 ss3 0 1
Bsoft3 0 ss3 I=v(ena3)*max(0,min(1/tss3,(1-v(ss3))*1e6))-(1-v(ena3))*v(ss3)/5u
Berr5 err5 0 V=(ref5*v(ss5)-v(fb5))*(1+p_r207*k5top/(p_r208*k5bot))
Berr3 err3 0 V=(ref3*v(ss3)-v(fb3))*(1+p_r202*k3top/(p_r204*k3bot))
* Operating input current limit minus half the CCM ripple; duty estimate only for this limiter.
Bi5limit ilimit5 0 V=(0.5+(imax5-0.5)*min(1,max(0,(v(ss5)-0.95)/0.05))
+ -0.5*max(0,v(raw))*(1-min(1,max(0,v(raw))/max(v(mid),0.3)))/(p_l201*l_scale*1.1meg))*eta5*max(0,v(raw))/max(0.30,max(v(raw),v(mid)))
Bi3limit ilimit3 0 V=min(imax3,max(0,(v(mid)-v(sys))/(0.25+rl)))
* Back-calculation anti-windup and finite inner current-response time.
Bpre5 pre5 0 V=kp5*v(err5)+v(int5)
Bcmd5 cmd5 0 V=v(ena5)*max(0,min(v(pre5),v(ilimit5)))
Cint5 int5 0 1
Bint5 0 int5 I=v(ena5)*(ki5*v(err5)+w5*(v(cmd5)-v(pre5)))-(1-v(ena5))*v(int5)/5u
Rinner5 cmd5 io5 1
Cinner5 io5 0 0.65u
Bout5 0 mid I=max(0,v(io5))
Binput5 raw 0 I=max(0,v(io5))*max(v(raw),v(mid))/(eta5*max(v(raw),0.5))+20u*v(ena5)
Bpre3 pre3 0 V=kp3*v(err3)+v(int3)
Bcmd3 cmd3 0 V=v(ena3)*max(0,min(v(pre3),v(ilimit3)))
Cint3 int3 0 1
Bint3 0 int3 I=v(ena3)*(ki3*v(err3)+w3*(v(cmd3)-v(pre3)))-(1-v(ena3))*v(int3)/5u
Rinner3 cmd3 io3 1
Cinner3 io3 0 0.45u
Bout3 0 sys I=max(0,v(io3))
Binput3 mid 0 I=max(0,v(io3))*max(0,v(sys))/(eta3*max(v(mid),0.5))+40u*v(ena3)
* Piecewise load, constant current above 3.0 V, resistive below to avoid a nonphysical sink.
Bload mod 0 I=v(load_cmd)*max(0,min(1,v(mod)/3.0))

