* U102 pass element with ILIM. Input/output storage and DPPM are explicit.
* LDO supply current includes the local capacitors, pull-ups and the USB bridge.
Bldo v3_drive 0 V=min(3.3,max(0,v(vbus)-0.25))
Rldo v3_drive v3_sense 2
Vaux v3_sense usb3 0
Cusb3 usb3 0 {p_c512+p_c513+p_c514+p_c516}
Cusb_in vbus 0 {p_c106+p_c107+p_c511}
Bauxdraw vbus 0 I=max(0,i(Vaux))
Bbridge vbus 0 I=min(1,max(0,v(vbus)/2))*(bridge_run*(1-v(sleep)) + bridge_sleep*v(sleep))
* Rp is powered by the remote source. Its CC current is outside the VBUS ammeter.
Brp_source cc_supply 0 V=v(port)
Brp cc_supply cc1 I=(v(cc_supply)-v(cc1))*((1-v(degrade))/rp+v(degrade)/56k)
Bact act_n 0 V=v(usb3)*(1-v(grant)*(1-v(sleep))) + 0.10*v(grant)*(1-v(sleep))*min(1,max(0,v(usb3)))
Rrd1 cc1 0 {p_r501}
Rrd2 cc2 0 {p_r502}
.include control.inc
* SGM2551A turn-on and turn-off are independently bounded in this averaged model.
Vunit one 0 1
Bhigh_req hi_req 0 V=(v(allow)>1.2 ? 1 : 0)
Blow_req lo_req 0 V=(v(low_allow)>1.2 ? 1 : 0)
Rhi_gate hi_req hi_gain 1k
Rlo_gate lo_req lo_gain 1k
Chi_gate hi_gain 0 .55u
Clo_gate lo_gain 0 .55u
* Positive copper network for the actual two three-terminal stars and the low path.
Vusense vbus bus_in 0
Rvcommon bus_in vb_star {max(1u,r_vbus_common*usb_tfac)}
Rvhi vb_star vb_hi {max(1u,r_vbus_high*usb_tfac)}
Rvlo vb_star vb_lo {max(1u,r_vbus_low*usb_tfac)}
Rohigh hi_out out_star {max(1u,r_chg_high*usb_tfac)}
Rolow lo_out out_star {max(1u,r_chg_low*usb_tfac)}
Rocommon out_star chg_in {max(1u,r_chg_common*usb_tfac)}
* U102 directly feeds U101 after CC qualifies. Both switches block reverse current.
Bhigh vb_hi hi_out I=max(0,min(ilim_scale*39/(p_r107/1k+3)*v(hi_gain),(v(vb_hi)-v(hi_out))/rpass))
Blow vb_lo gated_src I=max(0,min(ilim_scale*39/(p_r116/1k+3)*v(lo_gain),(v(vb_lo)-v(gated_src))/rpass))
Rboard gated_src gated {max(1u,r_low_feed*usb_tfac)}
C109 gated 0 {p_c109*cap_scale}
Rdischarge gated 0 100k
* SGM2531A slew profile tSS = 195000 * VIN * CSS; ENUV falling deglitch is typically 1 us.
Css ss_int 0 {p_c108} ic=0
Bss_charge 0 ss_int I=((v(gated)>3.85)&&(v(low_allow)>1.2) ? (v(ss_int)<v(gated) ? 1/195000 : 0) : -v(ss_int)/10)
Bss host_ss 0 V=min(max(0,v(gated)),max(0,v(ss_int)))
Bprecision gated lo_out I=((v(gated)>3.8)&&(v(low_allow)>1.2) ? max(0,min(low_scale*(.017+.0103*p_r113/1k),min((v(gated)-v(lo_out))/rguard,(v(host_ss)-v(lo_out))/.06))) : 0)
Bguard_iq gated 0 I=min(1,max(0,v(gated)/3.8))*.0005
Dbody lo_out gated body
.model body D(IS=10n N=1.15 RS=.04)
Ccin chg_in 0 {(p_c101+p_c104)*cap_scale}
Rcin chg_in 0 100k
* U101 averaged USB buck / charge arbitration. DPPM holds CHG_IN near 4.5V.
* 0.20V SYS headroom, DPPM interpolation and 90% efficiency are scenario assumptions.
Bsys_target syst 0 V=min(4.5,max(3.6,v(bat)+0.2))
Bcharger_cmd usb_out_a 0 V=max(0,min(3.0,(v(syst)-v(raw))/0.04))*min(1,max(0,(v(chg_in)-4.47)/0.03))
Busb_sys 0 raw I=v(usb_out_a)
Beta_in chg_in 0 I=v(usb_out_a)*max(0,v(raw))/(0.90*max(v(chg_in),1))
* BAT ideal-diode path with ETA6003's typical 50 mOhm; pack current positive on discharge.
Vcell cell 0 {pack_v}
Rpack cell wire_end {pack_r}
Vpack wire_end bat 0
C103 bat 0 {p_c103*cap_scale}
Bbat_path bat raw I=has_pack*max(0,(v(bat)-v(raw))/0.05)
* At 25 C: pack 10k NTC. NTC electrical boundary tests use a separate fixture.
R105 chg_in ntc {p_r105}
R106 ntc ts {p_r106}
Rpack_ntc ts 0 10k
Bichg ichg 0 V=has_pack*(1000/p_r104)*min(1,max(0,(v(raw)-v(bat)-0.04)/0.08))*min(1,max(0,(v(chg_in)-4.47)/0.03))
Bcharge raw bat I=v(ichg)
Craw raw 0 {(p_c102+p_c202)*cap_scale}
Rraw raw 0 1meg

