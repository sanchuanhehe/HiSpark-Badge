* U103 gates the high-current bypass independently of USB configuration.
* cc1/cc2 are connector voltages referenced to the sink ground.
R109 vbus cc_div {p_r109*k_bias}
* ME432AXG REF and cathode shorted. Finite-slope shunt, zero current below regulation.
Vshunt cc_div cathode 0
Bme432 cathode 0 I=max(0,(v(cathode)-shunt_v)/0.15)
R110 cc_div cc_ref {p_r110*k_top}
R111 cc_ref 0 {p_r111*k_bottom}
Bcmp1 diff1 0 V=v(cc1)-v(cc_ref)-vos
Bcmp2 diff2 0 V=v(cc2)-v(cc_ref)-vos
Scc1 cc_high_n 0 diff1 0 comp
Scc2 cc_high_n 0 diff2 0 comp
.model comp sw(ron=18 roff=1e10 vt=0 vh=0.00005)
R114 usb3 cc_high_n {p_r114}
D102 qual_n cc_high_n schottky
D101 qual_n host_link schottky
R112 host_link act_n {max(0.01,p_r112)}
.model schottky D(IS=0.2u N=1.10 RS=.25)
* Q102 is a P-channel logic switch driven by the diode-OR. Its output enables U105 and U106.
Bqsg sg_drive 0 V=v(usb3)-v(qual_n)
Sq102 usb3 low_allow sg_drive 0 logic_p
.model logic_p sw(ron=.1 roff=1e10 vt=.7 vh=.05)
R115 low_allow 0 {p_r115}
R102 usb3 qual_n {p_r102}
Sq101 allow 0 cc_high_n 0 nfet
.model nfet sw(ron=6 roff=1e10 vt=1.4 vh=0.05)
R101 usb3 allow {p_r101}
R108 allow 0 {p_r108}
C105 allow 0 {p_c105}

