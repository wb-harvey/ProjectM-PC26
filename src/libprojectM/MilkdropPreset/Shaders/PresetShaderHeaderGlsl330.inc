#define  M_PI   3.14159265359
#define  M_PI_2 6.28318530718
#define  M_INV_PI_2  0.159154943091895

uniform float4   rand_frame;    // random float4, updated each frame
uniform float4   rand_preset;   // random float4, updated once per *preset*
uniform float4   _c0;           // .xy: multiplier to use on UV's to paste
                                // an image fullscreen, *aspect-aware*
                                // .zw = inverse.
uniform float4   _c1, _c2, _c3, _c4;
uniform float4   _c5;           // .xy = scale, bias for reading blur1
                                // .zw = scale, bias for reading blur2
uniform float4   _c6;           // .xy = scale, bias for reading blur3
                                // .zw = blur1_min, blur1_max
uniform float4   _c7;           // .xy ~= float2(1024,768)
                                // .zw ~= float2(1/1024.0, 1/768.0)
uniform float4   _c8;           // .xyzw ~= 0.5 + 0.5 * cos(
                                //   time * float4(~0.3, ~1.3, ~5, ~20))
uniform float4   _c9;           // .xyzw ~= same, but using sin()
uniform float4   _c10;          // .xyzw ~= 0.5 + 0.5 * cos(
                                //   time * float4(~0.005, ~0.008, ~0.013,
                                //                 ~0.022))
uniform float4   _c11;          // .xyzw ~= same, but using sin()
uniform float4   _c12;          // .xyz = mip info for main image
                                // (.x=#across, .y=#down, .z=avg)
                                // .w = unused
uniform float4   _c13;          // .xy = blur2_min, blur2_max
                                // .zw = blur3_min, blur3_max
uniform float4   _c14;          // mouse (MilkDrop 3): .xy = position, 0..1 from the top left, -1 if outside
                                // .z = 1 while the left button is down, .w = 1 in the frame it is released
uniform float4   _c15;          // clock (BeatDrop): hour, minute, second, seconds since midnight
uniform float4   _c16;          // date (BeatDrop): year, month, day, weekday from 1 (Monday) to 7 (Sunday)
uniform float4   _a0, _a1, _a2, _a3, _a4, _a5, _a6, _a7, _a8; // beat, onset, band and voice values (MilkDrop 3)
uniform float4   _qa;           // q vars bank 1 [q1-q4]
uniform float4   _qb;           // q vars bank 2 [q5-q8]
uniform float4   _qc;           // q vars ...
uniform float4   _qd;           // q vars
uniform float4   _qe;           // q vars
uniform float4   _qf;           // q vars
uniform float4   _qg;           // q vars
uniform float4   _qh;           // q vars bank 8 [q29-q32]
uniform float4   _qi;           // q vars (MilkDrop 3)
uniform float4   _qj;           // q vars (MilkDrop 3)
uniform float4   _qk;           // q vars (MilkDrop 3)
uniform float4   _ql;           // q vars (MilkDrop 3)
uniform float4   _qm;           // q vars (MilkDrop 3)
uniform float4   _qn;           // q vars (MilkDrop 3)
uniform float4   _qo;           // q vars (MilkDrop 3)
uniform float4   _qp;           // q vars bank 16 [q61-q64]

// note: in general, don't use the current time w/the *dynamic* rotations!

// four random, static rotations, randomized at preset load time.
// minor translation component (<1).
uniform float4x3 rot_s1;
uniform float4x3 rot_s2;
uniform float4x3 rot_s3;
uniform float4x3 rot_s4;

// four random, slowly changing rotations.
uniform float4x3 rot_d1;
uniform float4x3 rot_d2;
uniform float4x3 rot_d3;
uniform float4x3 rot_d4;

// faster-changing.
uniform float4x3 rot_f1;
uniform float4x3 rot_f2;
uniform float4x3 rot_f3;
uniform float4x3 rot_f4;

// very-fast-changing.
uniform float4x3 rot_vf1;
uniform float4x3 rot_vf2;
uniform float4x3 rot_vf3;
uniform float4x3 rot_vf4;

// ultra-fast-changing.
uniform float4x3 rot_uf1;
uniform float4x3 rot_uf2;
uniform float4x3 rot_uf3;
uniform float4x3 rot_uf4;

// Random every frame.
uniform float4x3 rot_rand1;
uniform float4x3 rot_rand2;
uniform float4x3 rot_rand3;
uniform float4x3 rot_rand4;

#define time     _c2.x
#define fps      _c2.y
#define frame    _c2.z
#define progress _c2.w
#define bass _c3.x
#define mid  _c3.y
#define treb _c3.z
#define vol  _c3.w
#define bass_att _c4.x
#define mid_att  _c4.y
#define treb_att _c4.z
#define vol_att  _c4.w

// Beat, onset, band and voice values (MilkDrop 3), in the order of Audio::ExtraValue.
#define beat_pulse _a0.x
#define beat_phase _a0.y
#define beat_bpm _a0.z
#define beat_conf _a0.w
#define beat_count _a1.x
#define bar_phase _a1.y
#define onset _a1.z
#define onset_kick _a1.w
#define onset_snare _a2.x
#define onset_hat _a2.y
#define voice _a2.z
#define voice_att _a2.w
#define band1 _a3.x
#define band2 _a3.y
#define band3 _a3.z
#define band4 _a3.w
#define band5 _a4.x
#define band6 _a4.y
#define band7 _a4.z
#define band8 _a4.w
#define band1_att _a5.x
#define band2_att _a5.y
#define band3_att _a5.z
#define band4_att _a5.w
#define band5_att _a6.x
#define band6_att _a6.y
#define band7_att _a6.z
#define band8_att _a6.w
#define daw_play _a7.x
#define daw_bpm _a7.y
#define daw_pos _a7.z
#define daw_time _a7.w
#define daw_bar _a8.x
#define daw_sig_num _a8.y
#define daw_sig_den _a8.z

#define q1 _qa.x
#define q2 _qa.y
#define q3 _qa.z
#define q4 _qa.w
#define q5 _qb.x
#define q6 _qb.y
#define q7 _qb.z
#define q8 _qb.w
#define q9 _qc.x
#define q10 _qc.y
#define q11 _qc.z
#define q12 _qc.w
#define q13 _qd.x
#define q14 _qd.y
#define q15 _qd.z
#define q16 _qd.w
#define q17 _qe.x
#define q18 _qe.y
#define q19 _qe.z
#define q20 _qe.w
#define q21 _qf.x
#define q22 _qf.y
#define q23 _qf.z
#define q24 _qf.w
#define q25 _qg.x
#define q26 _qg.y
#define q27 _qg.z
#define q28 _qg.w
#define q29 _qh.x
#define q30 _qh.y
#define q31 _qh.z
#define q32 _qh.w
#define q33 _qi.x
#define q34 _qi.y
#define q35 _qi.z
#define q36 _qi.w
#define q37 _qj.x
#define q38 _qj.y
#define q39 _qj.z
#define q40 _qj.w
#define q41 _qk.x
#define q42 _qk.y
#define q43 _qk.z
#define q44 _qk.w
#define q45 _ql.x
#define q46 _ql.y
#define q47 _ql.z
#define q48 _ql.w
#define q49 _qm.x
#define q50 _qm.y
#define q51 _qm.z
#define q52 _qm.w
#define q53 _qn.x
#define q54 _qn.y
#define q55 _qn.z
#define q56 _qn.w
#define q57 _qo.x
#define q58 _qo.y
#define q59 _qo.z
#define q60 _qo.w
#define q61 _qp.x
#define q62 _qp.y
#define q63 _qp.z
#define q64 _qp.w

#define aspect   _c0
#define aspect_sd _c0

// .xy = (w,h); .zw = (1/(float)w, 1/(float)h)
#define texsize  _c7

#define roam_cos _c8
#define roam_sin _c9
#define slow_roam_cos _c10
#define slow_roam_sin _c11
#define mip_x   _c12.x
#define mip_y   _c12.y
#define mip_xy  _c12.xy
#define mip_avg _c12.z
#define blur1_min _c6.z
#define blur1_max _c6.w
#define blur2_min _c13.x
#define blur2_max _c13.y
#define blur3_min _c13.z
#define blur3_max _c13.w

#define mouse     _c14
#define mouse_x   _c14.x
#define mouse_y   _c14.y
#define mouse_z   _c14.z
#define mouse_w   _c14.w
#define mouse_pos _c14.xy

// Local date and time (BeatDrop).
#define sysTime             _c15
#define sysTimeHour         _c15.x
#define sysTimeMinute       _c15.y
#define sysTimeSecond       _c15.z
#define sysTimeTotalSeconds _c15.w
#define sysDate             _c16
#define sysDateYear         _c16.x
#define sysDateMonth        _c16.y
#define sysDateDay          _c16.z
#define sysDateWeekday      _c16.w

// There is no camera, so it looks like it's switched off (MilkDrop 3).
#define webcam_on       0.0
#define webcam_new      0.0
#define webcam_motion   0.0
#define webcam_motion_x 0.0
#define webcam_motion_y 0.0

#define sampler_FC_main sampler_fc_main
#define sampler_PC_main sampler_pc_main
#define sampler_FW_main sampler_fw_main
#define sampler_PW_main sampler_pw_main

#define GetMain(uv) (tex2D(sampler_main,uv).xyz)
#define GetPixel(uv) (tex2D(sampler_main,uv).xyz)
#define GetBlur1(uv) (tex2D(sampler_blur1,uv).xyz*_c5.x + _c5.y)
#define GetBlur2(uv) (tex2D(sampler_blur2,uv).xyz*_c5.z + _c5.w)
#define GetBlur3(uv) (tex2D(sampler_blur3,uv).xyz*_c6.x + _c6.y)

// Spectrum of the left channel (MilkDrop 3), 0..1, and its slowly falling peaks. The position is 0..1, or a frequency in Hz.
#define HAS_FFT_PEAK 1
#define get_fft(pos) (sqrt(tex2D(sampler_fft, float2(clamp((float)(pos), 0.0, 1.0), 0.25)).x))
#define get_fft_hz(freq) get_fft((freq) / 22050.0)
#define get_fft_peak(pos) (sqrt(tex2D(sampler_fft, float2(clamp((float)(pos), 0.0, 1.0), 0.75)).x))
#define get_fft_peak_hz(freq) get_fft_peak((freq) / 22050.0)

// Waveform (MilkDrop 3), -1..1. The position is 0..1.
#define get_wave_left(pos) (tex2D(sampler_wave, float2(clamp((float)(pos), 0.0, 1.0), 0.25)).x)
#define get_wave_right(pos) (tex2D(sampler_wave, float2(clamp((float)(pos), 0.0, 1.0), 0.75)).x)
#define get_wave(pos) ((get_wave_left(pos) + get_wave_right(pos)) * 0.5)

#define lum(x) (dot(x,float3(0.32,0.49,0.29)))
#define tex2d tex2D
#define tex3d tex3D
