* Continuous-conduction steady-state test. Duty chosen by volt-second and charge balance.
* Simulates physical conductors, switching branches, inductor copper and capacitor ESR.
* Control loop, dead time, switch capacitance, switching loss and EMI are outside this deck.
Vraw raw 0 {vin}
Rcoil1 raw l1 {rl}
L201 l1 sw5 {p_l201*l_scale} ic={i_bst}
Sboost_low sw5 0 g5 0 boost_low
Sboost_high sw5 mid 0 g5 boost_high
.model boost_low sw(ron=0.10 roff=10meg vt=0 vh=0.02)
.model boost_high sw(ron=0.11 roff=10meg vt=0 vh=0.02)
Vg5 g5 0 pulse(-1 1 0 1n 1n {dbst/fboost-1n} {1/fboost})
Rcmid mid cmid {esr5}
Cmid cmid 0 {(p_c201+p_c203)*cap_scale} ic={vt5}
Sbuck_high mid sw3 g3 0 buck_high
Sbuck_low sw3 0 0 g3 buck_low
.model buck_high sw(ron={rhi} roff=10meg vt=0 vh=0.02)
.model buck_low sw(ron={rlo} roff=10meg vt=0 vh=0.02)
Vg3 g3 0 pulse(-1 1 0 1n 1n {dbuck/fbuck-1n} {1/fbuck})
L202 sw3 l2 {p_l202*l_scale} ic={iload}
Rcoil2 l2 sys {rl}
Rcout sys cout {esr3}
Cout cout 0 {(p_c204+p_c205)*cap_scale} ic={vt3}
Rextra sys ce {esr3}
C210 ce 0 {p_c210*cap_scale*c210_relative} ic={vt3}
Rtrace sys mod {rtrace}
Rcm mod cm {esr3}
Cmod cm 0 {module_cap*cap_scale} ic={vt3-rtrace*iload}
Ibadge mod 0 {iload}

