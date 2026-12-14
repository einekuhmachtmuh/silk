# 原始碼變數與函數清冊

> 基準：`native-d3d11-foundation` 的 commit [20b62fff62f49058e975b71fa72570677c15b687](https://github.com/einekuhmachtmuh/silk/commit/20b62fff62f49058e975b71fa72570677c15b687)（2026-12-14）。
> 本文件只盤點該 commit 中以 C 與 HLSL 編寫的程式碼；**不解析或列入 `silk.html` 的程式碼清單**。行號以該 commit 原始檔為準。
>
> 範圍定義：
> - 函數列出本專案程式碼的定義；標頭檔宣告、函數指標型別及系統／第三方函數不混入定義清單。
> - 變數列出參數、區域變數、檔案範圍變數與結構／enum 成員的自有識別字；同一宣告行以逗號分隔。
> - 巨集／enum 常數另列，避免把編譯期常數誤當一般變數。
> - Windows、Direct3D、WIC、CRT、HLSL intrinsic 等外部介面名稱是型別或呼叫依賴，不當作本專案自有宣告。
> - 清冊為宣告層級索引；函數呼叫及變數使用點不逐次重複列出。後續程式碼修改應更新行號與項目。
>
> ## 語言／來源分布
>
> | 分類 | 來源 |
> |---|---|
> | C | `src/*.c`、`src/*.h`、`tests/*.c`、`tools/*.c` |
> | HLSL | `shaders/*.hlsl` |
>
> ## C

### `src/app.h`

**函數定義（原始檔行號；參數列於簽章）**
- 無
**變數宣告（原始檔行號：識別字；包含函數區域變數及結構成員）**
- 8: instance
- 9: window
- 10: renderer
- 11: scene
- 12: drag_index
- 13: drag_enabled
- 14: skirt_drag
- 15: camera_drag
- 16: drag_hit
- 17: drag_delta
- 18: drag_origin_x
- 19: drag_origin_y
- 20: drag_yaw
- 21: drag_pitch
- 22: drag_settle_time
- 23: drag_point
- 24: running
**巨集／enum 常數／typedef 結構型別**
`SILK_APP_H`、`SilkApp`

### `src/geometry.c`

**函數定義（原始檔行號；參數列於簽章）**
- 63 `silk_geometry_clamp_float(x, a, b)`
- 67 `silk_geometry_smoothstep(a, b, x)`
- 72 `silk_geometry_gaussian_weight(x, c, w)`
- 77 `silk_geometry_make_vec3(x, y, z)`
- 82 `silk_geometry_subtract_vec3(a, b)`
- 86 `silk_geometry_cross_vec3(a, b)`
- 90 `silk_geometry_normalize_vec3(v)`
- 102 `silk_geometry_normalize_vec3_or_zero(v)`
- 115 `silk_geometry_sample_curve(rows, count, x, column)`
- 169 `silk_geometry_sample_profile(y, c)`
- 173 `silk_geometry_calculate_half_depth(y)`
- 177 `silk_geometry_sample_torso_section(y, width, front, back)`
- 183 `silk_geometry_sample_pelvic_surface(y, sn, cs)`
- 210 `silk_geometry_sample_half_pelvis(y, side, sn, cs)`
- 225 `silk_geometry_calculate_stance_height(y, side)`
- 229 `silk_geometry_calculate_adductor_width(y, medial, c)`
- 236 `silk_geometry_calculate_leg_center(y, side, x, z)`
- 246 `silk_geometry_sample_thigh_surface(u, v, side)`
- 353 `silk_geometry_calculate_leg_azimuth(u, side)`
- 358 `silk_geometry_calculate_cut_height(theta)`
- 363 `silk_geometry_calculate_saddle_floor(f)`
- 377 `silk_geometry_compare_arch_samples(a, b)`
- 395 `silk_geometry_calculate_gluteal_fold(ax)`
- 399 `silk_geometry_prepare_arch_offsets()`
- 463 `silk_geometry_sample_leg_point(u, v, side, gap)`
- 557 `silk_geometry_calculate_course_offset(theta)`
- 564 `silk_geometry_calculate_course_height(h, offset)`
- 568 `silk_geometry_calculate_rise_height(h)`
- 573 `silk_geometry_calculate_brief_waist(theta)`
- 580 `silk_geometry_calculate_inguinal_recess(x, y)`
- 588 `silk_geometry_sample_saddle_rail(theta, side, y)`
- 601 `silk_geometry_sample_tights_form(theta, side, y)`
- 605 `silk_geometry_calculate_saddle_normal(theta, y, ny, nz)`
- 637 `silk_geometry_sample_tights_support(theta, side, y)`
- 679 `silk_geometry_sample_tights_point(u, v, side)`
- 694 `silk_geometry_sample_saddle_section(theta, y)`
- 722 `silk_geometry_set_particle(p, v)`
- 730 `silk_geometry_calculate_abdomen_azimuth(u)`
- 737 `silk_geometry_sample_abdomen_point(u, v)`
- 783 `silk_geometry_sample_body_point(opaque, u, v)`
- 806 `silk_geometry_calculate_waist_fit(y)`
- 810 `silk_geometry_sample_skirt_field(field, x, y, z)`
- 827 `silk_geometry_build_skirt_hull(ctx)`
- 967 `silk_geometry_calculate_waist_radius(y, nx, nz)`
- 978 `silk_geometry_calculate_waist_support(ctx, y, nx, nz)`
- 985 `silk_geometry_calculate_fitted_waist_radius(ctx, y, nx, nz)`
- 992 `silk_geometry_sample_fold_pleat(phase, column)`
- 1006 `silk_geometry_sample_skirt_point(opaque, u, v)`
- 1041 `silk_geometry_append_mesh(mesh, uc, vc, point, context)`
- 1087 `silk_geometry_compute_mesh_normals(mesh)`
- 1118 `silk_geometry_build_body(arg)`
- 1161 `silk_geometry_build_skirt(arg)`
- 1189 `silk_geometry_build_stock_attributes(scene)`
- 1334 `silk_geometry_build_stockings(arg)`
**變數宣告（原始檔行號：識別字；包含函數區域變數及結構成員）**
- 13: kind
- 14: side
- 17: silk_geometry_profile
- 69: t
- 74: q
- 79: p
- 92: q
- 104: q
- 118: slope0, slope1, h, t, q, da, db, w0, w1, h0, h1, left, right
- 212: theta
- 215: phi
- 219: z, anterior
- 232: q
- 248: y, a, s, c, medial
- 249: rx, rz, cx, cz, anterior, posterior
- 254: point, upper
- 255: blend, saddle, medial_join, to_seat, to_belly, depth_blend, upper_volume, front, apron, underturn
- 329: turn
- 341: silk_geometry_leg_opening
- 355: a
- 360: degrees
- 370: silk_geometry_arch_center_y, silk_geometry_arch_center_z
- 371: silk_geometry_arch_offsets
- 372: silk_geometry_arch_offsets_ready
- 375: angle, radius
- 379: x, y
- 401: contour
- 402: i, k
- 407: theta
- 408: y
- 409: u
- 410: p
- 411: z, h
- 418: f
- 419: theta
- 420: y
- 421: u
- 422: p
- 423: z, h
- 430: theta
- 431: y
- 433: u
- 434: p
- 435: z, h
- 443: angle, old, depth, radius
- 452: span
- 453: t
- 465: p
- 466: y
- 469: h, z, r
- 477: offset
- 488: cosine, ax, h
- 494: cx, cz, dx, dh, thigh, belly, overlap, skin
- 506: under_seam
- 514: section_y
- 515: peak
- 516: inset
- 517: breadth
- 524: target
- 531: ax, fold_y
- 532: span
- 533: back
- 534: turn
- 541: cx, cz, medial
- 542: sewn
- 544: dx, dz, r
- 559: angle, end
- 560: cut
- 575: t
- 576: f, front, back
- 582: ax, height
- 583: reach
- 584: width
- 592: u
- 596: phi
- 607: d
- 608: front
- 609: angle
- 610: along
- 613: a
- 614: b
- 619: a
- 620: b
- 624: len
- 639: d
- 640: p
- 641: across
- 642: up
- 645: n
- 649: medial, ax, cut, ny, nz
- 650: seam
- 662: anterior
- 663: over
- 681: theta
- 682: h
- 683: y
- 691: a, b
- 692: ny, nz, bow, relief, width
- 696: s
- 697: ny, nz, d, u
- 698: across, up, n
- 711: slope
- 712: limit
- 732: signed_u, absolute
- 733: angle
- 739: angle, sn, cs, y
- 740: width, front, back, x, pz, dy, dx, front_weight, relief, ax, rise, belly
- 741: rectus, midline, tendinous, oblique, furrow, abdominal_plane, pocket_width
- 742: hollow, lid_y, hood, lower_fold
- 785: ctx
- 790: start
- 791: finish
- 792: a
- 793: y
- 804: radii, hanging
- 812: center_z
- 818: az
- 819: fa
- 820: i
- 821: u, v
- 822: k
- 823: lo
- 824: hi
- 830: rings, liners
- 831: supports, sn, cs
- 832: j, a, k, i
- 833: dy
- 840: angle
- 846: y
- 847: ring_count
- 850: side, leg
- 856: u
- 857: h
- 859: iter
- 862: p
- 885: best
- 888: edge
- 891: p
- 892: q
- 901: hull, surface, liner
- 904: dot
- 911: edge
- 914: p, q
- 915: px, pz, dx, dz
- 916: det
- 919: t
- 930: edge
- 933: p, q
- 934: px, pz, dx, dz
- 935: det
- 938: t
- 948: padding
- 961: slope
- 969: width, front, back, depth, offset, a, b, disc
- 980: skin
- 981: layers
- 982: top
- 987: r, span
- 988: chord
- 1008: ctx
- 1009: sector, f
- 1010: amount
- 1012: phase
- 1015: a
- 1018: panel_sag
- 1020: hip_curve, width
- 1021: depth
- 1022: radius, nx, nz
- 1023: front
- 1024: waist_top
- 1025: seam_y
- 1026: hem_balance
- 1029: support
- 1030: lip
- 1031: gutter
- 1032: valley
- 1033: available
- 1034: separation
- 1035: r
- 1036: fitted
- 1043: rows, cols, count, ic, base
- 1044: vertices
- 1045: indices
- 1046: i, j, k
- 1060: u, v
- 1061: p
- 1062: o
- 1074: a, b, q
- 1089: i
- 1092: ia, ib, ic
- 1093: a, b, c
- 1096: n
- 1110: v
- 1111: n
- 1120: scene
- 1121: left, right, yoke, abdomen
- 1122: first, i, j
- 1139: u
- 1140: v
- 1141: start
- 1142: finish
- 1143: vertex
- 1153: u
- 1154: vertex
- 1163: scene
- 1164: ctx
- 1172: sim_phases
- 1173: sim_rest
- 1174: row, col
- 1179: u
- 1180: v
- 1191: cols
- 1192: grid
- 1193: saddle_cols
- 1194: vertex_normals
- 1195: id, index
- 1204: ia
- 1205: ib
- 1206: ic
- 1207: a, b, c
- 1208: pa, pb, pc, face_normal
- 1235: left, right, down, up
- 1236: p, across, vertical, normal, axis, wale
- 1237: attribute
- 1238: blend
- 1242: leg
- 1243: local
- 1244: row
- 1245: column
- 1246: left_column
- 1247: right_column
- 1248: base
- 1257: local
- 1258: row
- 1259: column
- 1260: base
- 1283: node_id
- 1286: node
- 1289: face_index
- 1293: face
- 1294: a
- 1295: b
- 1296: c
- 1297: pa
- 1298: pb
- 1299: pc
- 1300: face_normal
- 1336: scene
- 1337: cols, rows
- 1338: grid, leg_count
- 1339: saddle_cols, saddle_rows
- 1340: saddle_count, total
- 1341: index_capacity
- 1342: saddle_start
- 1343: saddle_end
- 1344: sections
- 1345: section_theta, section_y
- 1346: leg, j, i, cursor, row
- 1356: side
- 1357: base
- 1361: id
- 1362: u, v
- 1363: p
- 1371: u
- 1372: theta
- 1373: a, b
- 1388: theta
- 1397: f
- 1398: theta
- 1406: theta
- 1416: base
- 1420: id
- 1421: f, arch
- 1422: x
- 1423: lift
- 1437: a, b
**巨集／enum 常數／typedef 結構型別**
`SILK_GEOMETRY_PROFILE_COUNT ((unsigned)`、`SILK_GEOMETRY_TORSO_COUNT ((unsigned)`、`SILK_GEOMETRY_ARCH_COUNT ((unsigned)`、`SILK_GEOMETRY_TORSO_HEIGHT`、`SILK_GEOMETRY_LOWER_ABDOMEN_Y`、`SILK_GEOMETRY_NAVEL_HEIGHT`、`SILK_GEOMETRY_TORSO_FRAME_TOP (SILK_GEOMETRY_NAVEL_HEIGHT + .170f)`、`SILK_GEOMETRY_TORSO_MESH_TOP (SILK_GEOMETRY_TORSO_FRAME_TOP + .038f)`、`SILK_GEOMETRY_PI_F`、`SILK_GEOMETRY_SQRT_HALF`、`SILK_GEOMETRY_SADDLE_ANGLE (0.75f * SILK_GEOMETRY_PI_F)`、`SILK_GEOMETRY_TIGHTS_TOP`、`SILK_GEOMETRY_SADDLE_COURSE (114.0f * SILK_GEOMETRY_TORSO_HEIGHT / 140.0f)`、`SILK_GEOMETRY_OPENING_COUNT ((unsigned)`、`SILK_GEOMETRY_ARCH_SAMPLES`、`SILK_GEOMETRY_SEAT_COUNT ((unsigned)`、`SILK_GEOMETRY_SKIRT_HULL_Y`、`SILK_GEOMETRY_SKIRT_HULL_A`、`SILK_GEOMETRY_SKIRT_MIN_Y`、`SILK_GEOMETRY_SKIRT_MAX_Y`、`SilkPointContext`、`SilkArchSample`、`SilkSaddleSection`、`SilkSkirtContext`

### `src/geometry.h`

**函數定義（原始檔行號；參數列於簽章）**
- 無
**變數宣告（原始檔行號：識別字；包含函數區域變數及結構成員）**
- 無
**巨集／enum 常數／typedef 結構型別**
`SILK_GEOMETRY_H`

### `src/jobs.c`

**函數定義（原始檔行號；參數列於簽章）**
- 33 `silk_jobs_worker_main(opaque)`
- 69 `silk_jobs_init(worker_count)`
- 106 `silk_jobs_submit(callback, argument)`
- 127 `silk_jobs_wait()`
- 138 `silk_jobs_shutdown()`
**變數宣告（原始檔行號：識別字；包含函數區域變數及結構成員）**
- 11: callback
- 12: argument
- 17: lock
- 18: wake
- 19: idle
- 20: workers
- 21: worker_count
- 22: read_index
- 23: write_index
- 24: queued
- 25: running
- 26: stopping
- 27: queue
- 30: silk_jobs_pool
- 31: silk_jobs_pool_ready
- 35: pool
- 39: job
- 71: info
- 72: i
- 90: handle
- 140: i
**巨集／enum 常數／typedef 結構型別**
`SILK_JOBS_QUEUE_CAPACITY`、`SILK_JOBS_MAX_WORKERS`、`SilkJob`

### `src/jobs.h`

**函數定義（原始檔行號；參數列於簽章）**
- 無
**變數宣告（原始檔行號：識別字；包含函數區域變數及結構成員）**
- 無
**巨集／enum 常數／typedef 結構型別**
`SILK_JOBS_H`、`SilkJobPool`、`SilkJobCallback`

### `src/main.c`

**函數定義（原始檔行號；參數列於簽章）**
- 5 `WinMain(instance, previous, command_line, show)`
**變數宣告（原始檔行號：識別字；包含函數區域變數及結構成員）**
- 3: silk_main_app
- 7: frequency, previous_time, current_time
- 8: message
- 96: dt
- 97: elapsed
**巨集／enum 常數／typedef 結構型別**
無

### `src/renderer.c`

**函數定義（原始檔行號；參數列於簽章）**
- 35 `silk_blob_size(blob)`
- 40 `silk_blob_release(blob)`
- 46 `silk_hresult_ok(operation, hr)`
- 58 `silk_log_invalid(operation)`
- 65 `silk_mat_identity(m)`
- 71 `silk_mat_mul(out, a, b)`
- 88 `silk_dot3(a, b)`
- 93 `silk_sub3(a, b)`
- 99 `silk_cross3(a, b)`
- 105 `silk_normalize3(v)`
- 117 `silk_mat_look_at_lh(out, eye, target)`
- 145 `silk_camera_overview_height(r)`
- 152 `silk_camera_height(r)`
- 157 `silk_camera_target_y(r)`
- 162 `silk_mat_orthographic_lh(out, width, height, near_z, far_z)`
- 172 `silk_update_camera(r, cb, tint)`
- 198 `silk_create_shader_blob(file, entry, target, blob)`
- 233 `silk_create_buffer(r, label, bytes, bind_flags, usage, cpu_access, initial, out)`
- 265 `silk_create_mesh_buffers(r, label, mesh, vb, ib)`
- 298 `silk_create_dynamic_mesh_buffers(r, label, mesh, vb, ib)`
- 332 `silk_upload_dynamic_mesh(context, buffer, mesh)`
- 346 `silk_create_particle_buffers(r, scene)`
- 407 `silk_create_structured_srv(r, label, count, stride, initial, buffer, srv)`
- 449 `silk_create_stitch_buffers(r, scene)`
- 488 `silk_create_wool_texture(r)`
- 575 `silk_create_targets(r)`
- 630 `silk_create_states(r)`
- 665 `silk_renderer_init(r, window, scene)`
- 1036 `silk_renderer_resize(r, width, height)`
- 1062 `silk_renderer_destroy(r)`
**變數宣告（原始檔行號：識別字；包含函數區域變數及結構成員）**
- 50: message
- 60: message
- 73: t
- 74: r, c, k
- 79: v
- 95: r
- 101: r
- 107: q
- 119: up
- 120: z
- 121: x
- 122: y
- 147: aspect
- 148: height
- 174: view, projection, world_view
- 175: cp
- 176: height
- 177: aspect
- 178: camera_distance
- 179: target
- 200: errors
- 218: message
- 219: details
- 242: desc
- 243: data
- 244: hr
- 267: operation
- 301: operation
- 334: mapped
- 335: hr
- 348: desc
- 349: data
- 350: srv
- 351: uav
- 352: operation
- 353: i
- 415: desc
- 416: data
- 417: view
- 490: texture_desc
- 491: sampler_desc
- 492: format_support
- 493: pixels
- 494: hr
- 577: back
- 578: depth_desc
- 579: dsv_desc
- 580: hr
- 618: vp
- 632: blend
- 633: depth
- 634: raster
- 667: requested
- 668: obtained
- 669: swap_desc
- 670: threading
- 671: solid_vs_blob, stock_vs_blob
- 672: skirt_vs_blob, pile_vs_blob
- 673: blob
- 674: solid_elements
- 675: stock_element
- 676: skirt_elements
- 677: cb_desc
- 678: hr
- 679: failure_stage
- 680: diagnostic
- 681: failure_detail
- 682: flags
- 692: rc
- 991: diagnostic
- 1023: message
- 1046: hr
**巨集／enum 常數／typedef 結構型別**
`SAFE_RELEASE(p)`、`SILK_CAMERA_BASE_DISTANCE`、`SILK_CAMERA_BASE_HEIGHT`

### `src/renderer.h`

**函數定義（原始檔行號；參數列於簽章）**
- 無
**變數宣告（原始檔行號：識別字；包含函數區域變數及結構成員）**
- 14: mvp
- 15: world
- 16: camera
- 17: tint
- 22: dt
- 23: time
- 24: wind_strength
- 25: drag_strength
- 26: particle_count
- 27: grid_u
- 28: grid_v
- 29: grid_stride
- 30: drag_enabled
- 31: drag_index
- 32: drag_x
- 33: drag_y
- 34: drag_z
- 35: stiffness
- 36: pad0
- 37: pad1
- 38: drag_origin_x
- 39: drag_origin_y
- 40: drag_origin_z
- 41: pad2
- 42: drag_u
- 43: drag_v
- 44: drag_radius
- 45: pad4
- 46: stitch_patch_enabled
- 47: stitch_pad
- 52: device
- 53: context
- 54: swap_chain
- 55: rtv
- 56: depth_texture
- 57: dsv
- 59: solid_vs
- 60: solid_ps
- 61: stock_vs
- 62: stock_ps
- 63: skirt_vs
- 64: skirt_pile_vs
- 65: skirt_ps
- 66: skirt_pile_ps
- 67: hem_ps
- 68: waistband_ps
- 69: cloth_cs
- 70: solid_layout
- 71: skirt_layout
- 72: stock_layout
- 73: camera_cb
- 74: cloth_cb
- 75: stock_blend
- 76: stock_depth
- 77: rasterizer
- 78: wool_texture
- 79: wool_srv
- 80: skin_photo_texture
- 81: skin_grain_texture
- 82: skin_dermis_texture
- 83: skin_photo_srv
- 84: skin_grain_srv
- 85: skin_dermis_srv
- 86: fabric_sampler
- 88: body_vb
- 89: body_ib
- 90: body_index_count
- 91: skirt_vb
- 92: skirt_ib
- 93: skirt_index_count
- 94: hem_vb
- 95: hem_ib
- 96: hem_index_count
- 97: waistband_vb
- 98: waistband_ib
- 99: waistband_index_count
- 100: stock_uv_vb
- 101: stock_attribute_buffer
- 102: stock_attribute_srv
- 103: stock_ib
- 104: stock_index_count
- 106: stitch_node_buffer
- 107: stitch_node_srv
- 108: stitch_particle_node_buffer
- 109: stitch_particle_node_srv
- 110: stitch_adjacency_buffer
- 111: stitch_adjacency_srv
- 112: stitch_face_buffer
- 113: stitch_face_srv
- 115: particle_buffer
- 116: particle_srv
- 117: particle_uav
- 118: current_particle_buffer
- 119: cloth_is_rest
- 120: fatal_error
- 121: cloth_accumulator
- 123: window
- 124: width
- 125: height
- 126: yaw
- 127: pitch
- 128: distance
- 129: view_projection
- 130: world
- 131: initialized
- 132: driver_command_lists
- 133: driver_concurrent_creates
- 147: renderer, scene, mouse_x, mouse_y
- 150: renderer, scene, mouse_x, mouse_y
**巨集／enum 常數／typedef 結構型別**
`SILK_RENDERER_H`、`COBJMACROS`、`WIN32_LEAN_AND_MEAN`、`SilkCameraCB`、`SilkClothCB`、`SilkRenderer`

### `src/renderer_draw.c`

**函數定義（原始檔行號；參數列於簽章）**
- 8 `silk_renderer_dispatch_cloth(r, scene, dt, elapsed, drag_index, drag_origin, drag_point, drag_enabled)`
- 98 `silk_renderer_draw_textile(r, vb, ib, index_count, vertex_shader, pixel_shader, tint, transparent)`
- 135 `silk_renderer_draw_skirt(r, tint)`
- 142 `silk_renderer_draw_hem(r, tint)`
- 147 `silk_renderer_draw_waistband(r, tint)`
- 154 `silk_renderer_draw_solid(r, vb, ib, index_count, tint)`
- 181 `silk_renderer_draw(r, scene, dt, elapsed, drag_index, drag_origin, drag_point, drag_enabled)`
**變數宣告（原始檔行號：識別字；包含函數區域變數及結構成員）**
- 17: cb
- 18: src
- 19: dst
- 20: cbuffer
- 21: null_uav
- 22: substep
- 48: local
- 49: row
- 50: column
- 56: chart_column
- 57: leg_base
- 58: row_base
- 59: left_column
- 60: right_column
- 61: left
- 62: right
- 63: dx
- 64: dy
- 65: dz
- 77: initial_count
- 78: srvs
- 79: null_srvs
- 107: stride, offset
- 108: cb
- 109: wool
- 110: null_srv
- 111: sampler
- 112: null_sampler
- 155: stride, offset
- 156: cb
- 157: skin_srvs
- 158: null_srvs
- 159: sampler
- 160: null_sampler
- 188: body_tint
- 189: skirt_tint
- 190: hosiery_tint
- 191: clear
- 192: cb
- 193: stride, offset
- 194: present_result
- 195: fixed_dt
- 196: particles
- 249: stock_srvs
- 257: null_srvs
- 263: message
- 271: removed_reason
**巨集／enum 常數／typedef 結構型別**
無

### `src/renderer_internal.h`

**函數定義（原始檔行號；參數列於簽章）**
- 無
**變數宣告（原始檔行號：識別字；包含函數區域變數及結構成員）**
- 無
**巨集／enum 常數／typedef 結構型別**
`SILK_RENDERER_INTERNAL_H`

### `src/renderer_pick.c`

**函數定義（原始檔行號；參數列於簽章）**
- 6 `silk_dot3(a, b)`
- 10 `silk_sub3(a, b)`
- 15 `silk_cross3(a, b)`
- 20 `silk_camera_overview_height(r)`
- 26 `silk_camera_height(r)`
- 30 `silk_camera_target_y(r)`
- 34 `silk_renderer_intersect_ray_triangle(origin, direction, a, b, c, distance, bary_u, bary_v)`
- 66 `silk_renderer_pick_surface(r, scene, mouse_x, mouse_y, hit)`
- 272 `silk_renderer_pick_particle(r, scene, mouse_x, mouse_y, particle_index)`
- 283 `silk_renderer_skirt_drag_delta(r, dx, dy)`
- 310 `silk_renderer_drag_target(r, origin, dx, dy)`
**變數宣告（原始檔行號：識別字；包含函數區域變數及結構成員）**
- 12: r
- 17: r
- 22: aspect
- 23: height
- 43: edge1, edge2
- 44: pvec, tvec, qvec
- 45: determinant, inverse, u, v, t
- 69: cp, sp, sy, cy, aspect, ortho_height, ndc_x, ndc_y
- 70: origin, forward, right, up, direction, hit_point
- 71: best
- 72: i
- 94: horizontal
- 95: vertical
- 105: ia, ib, ic
- 106: a, b, c
- 107: distance, u, v
- 139: a, b, c
- 140: distance, u, v, w, uvx, uvy
- 141: across, down, fx, fy
- 142: col, row, stride, oa, ob
- 192: outer
- 193: weight
- 202: ia, ib, ic
- 203: a, b, c
- 204: distance, u, v
- 235: ia, ib, ic
- 236: pa, pb, pc
- 237: a, b, c
- 238: distance, u, v, w
- 275: hit
- 285: result, forward, right, up
- 286: cp, sp, sy, cy, scale, move_x, move_y, distance, depth, clamp_scale
- 312: target
- 313: cp, sp, sy, cy, right_x, right_z, up_x, up_y, up_z, eye_x, eye_y, eye_z
- 314: scale
- 332: move_x, move_y
- 333: distance
- 334: depth
**巨集／enum 常數／typedef 結構型別**
`SILK_CAMERA_BASE_DISTANCE`、`SILK_CAMERA_BASE_HEIGHT`

### `src/resource.h`

**函數定義（原始檔行號；參數列於簽章）**
- 無
**變數宣告（原始檔行號：識別字；包含函數區域變數及結構成員）**
- 6: SILK_RESOURCE_SKIN_PHOTO
- 456: SILK_RESOURCE_SKIN_GRAIN
- 1474: SILK_RESOURCE_SKIN_DERMIS
**巨集／enum 常數／typedef 結構型別**
`SILK_RESOURCE_H`、`SILK_RESOURCE_SKIN_PHOTO_SIZE (sizeof(SILK_RESOURCE_SKIN_PHOTO)`、`SILK_RESOURCE_SKIN_GRAIN_SIZE (sizeof(SILK_RESOURCE_SKIN_GRAIN)`、`SILK_RESOURCE_SKIN_DERMIS_SIZE (sizeof(SILK_RESOURCE_SKIN_DERMIS)`

### `src/resources.c`

**函數定義（原始檔行號；參數列於簽章）**
- 19 `silk_resources_hresult_ok(operation, hr)`
- 31 `silk_resources_log_invalid(operation)`
- 84 `silk_resources_wic_set_failure(error, error_capacity, name, step, hr)`
- 104 `silk_resources_wic_check(error, error_capacity, name, step, hr)`
- 113 `silk_resources_create_wic_texture(renderer, factory, name, filename, texture, srv, error, error_capacity)`
- 294 `silk_resources_load_skin_textures(renderer, error, error_capacity)`
- 359 `silk_resources_release_skin_textures(renderer)`
**變數宣告（原始檔行號：識別字；包含函數區域變數及結構成員）**
- 23: message
- 33: message
- 122: decoder
- 123: frame
- 124: converter
- 125: pixels, row_buffer
- 126: row_bytes
- 127: width, height, support, row
- 128: pixel_bytes
- 129: desc
- 130: initial
- 131: hr
- 132: success
- 133: generate_mips
- 201: top
- 202: bottom
- 262: diagnostic
- 281: diagnostic
- 296: factory
- 297: hr
- 298: result
- 299: com_initialized
**巨集／enum 常數／typedef 結構型別**
`SILK_RESOURCES_SAFE_RELEASE(interface_pointer)`

### `src/resources.h`

**函數定義（原始檔行號；參數列於簽章）**
- 無
**變數宣告（原始檔行號：識別字；包含函數區域變數及結構成員）**
- 無
**巨集／enum 常數／typedef 結構型別**
`SILK_RESOURCES_H`

### `src/scene.c`

**函數定義（原始檔行號；參數列於簽章）**
- 10 `silk_scene_is_complete(scene)`
- 44 `silk_scene_build(scene)`
- 84 `silk_scene_destroy(scene)`
**變數宣告（原始檔行號：識別字；包含函數區域變數及結構成員）**
- 46: body_submitted, hosiery_submitted
**巨集／enum 常數／typedef 結構型別**
無

### `src/scene_internal.h`

**函數定義（原始檔行號；參數列於簽章）**
- 無
**變數宣告（原始檔行號：識別字；包含函數區域變數及結構成員）**
- 無
**巨集／enum 常數／typedef 結構型別**
`SILK_SCENE_INTERNAL_H`

### `src/silk.h`

**函數定義（原始檔行號；參數列於簽章）**
- 無
**變數宣告（原始檔行號：識別字；包含函數區域變數及結構成員）**
- 無
**巨集／enum 常數／typedef 結構型別**
`SILK_H`

### `src/silk_types.h`

**函數定義（原始檔行號；參數列於簽章）**
- 無
**變數宣告（原始檔行號：識別字；包含函數區域變數及結構成員）**
- 21: x, y, z
- 26: position
- 27: normal
- 28: uv
- 29: detail
- 34: vertices
- 35: indices
- 36: vertex_count
- 37: index_count
- 52: surface
- 53: particle_index
- 54: triangle
- 55: barycentric
- 56: point
- 57: distance
- 63: position
- 64: velocity
- 65: rest
- 70: rest_wale
- 71: rise_weave
- 76: representative
- 77: adjacent_offset
- 78: adjacent_count
- 79: face_offset
- 80: face_count
- 81: copy_count
- 82: weight
- 83: load_weight
- 88: a
- 89: b
- 90: c
- 95: body
- 96: skirt
- 97: hem_facing
- 98: waistband
- 99: skirt_sim
- 100: particles
- 101: stock_uv
- 102: stock_attributes
- 103: stock_indices
- 104: stock_vertex_count
- 105: stock_index_count
- 106: stock_stitch_ids
- 107: stitch_nodes
- 108: stitch_adjacency
- 109: stitch_faces
- 110: stitch_node_count
- 111: stitch_adjacency_count
- 112: stitch_face_count
- 113: stitch_shared_node_count
- 114: stitch_patch_active
- 115: stitch_weights_dirty
**巨集／enum 常數／typedef 結構型別**
`SILK_TYPES_H`、`SILK_SOCK_U`、`SILK_SKIRT_RENDER_U`、`SILK_SKIRT_RENDER_V`、`SILK_SKIRT_SIM_U`、`SILK_SKIRT_SIM_V`、`SILK_SOCK_V`、`SILK_GRID_VERTS ((SILK_SOCK_U + 1u)`、`SILK_LEG_PARTICLE_COUNT (2u * SILK_GRID_VERTS)`、`SILK_SADDLE_U`、`SILK_SADDLE_V`、`SILK_SADDLE_VERTS ((SILK_SADDLE_U + 1u)`、`SILK_PARTICLE_COUNT (SILK_LEG_PARTICLE_COUNT + SILK_SADDLE_VERTS)`、`SILK_PI`、`SILK_PICK_NONE`、`SILK_PICK_STOCKING`、`SILK_PICK_SKIRT`、`SILK_PICK_BLOCKED`、`SilkVec3`、`SilkVertex`、`SilkMesh`、`SilkSkirtSim`、`SilkPickSurface`、`SilkPickHit`、`SilkParticle`、`SilkStockAttribute`、`SilkStitchNode`、`SilkStitchFace`、`SilkSceneData`

## C（續）：裙裝／針織／測試／工具與 HLSL

### `src/skirt.c`

**函數定義（原始檔行號）**
- 106 `silk_skirt_clamp_value(x, a, b)`
- 111 `silk_skirt_smoothstep(a, b, x)`
- 117 `silk_skirt_add_vec3(a, b)`
- 123 `silk_skirt_subtract_vec3(a, b)`
- 129 `silk_skirt_scale_vec3(a, s)`
- 135 `silk_skirt_dot_vec3(a, b)`
- 140 `silk_skirt_length_vec3(a)`
- 145 `silk_skirt_cross_vec3(a, b)`
- 151 `silk_skirt_normalize_vec3(v)`
- 164 `silk_skirt_calculate_fold_slope(i, column)`
- 187 `silk_skirt_sample_fold_profile(x, column)`
- 206 `silk_skirt_calculate_fold_depth(phase)`
- 211 `silk_skirt_calculate_pleat_factor(v)`
- 216 `silk_skirt_get_node_index(column, row)`
- 221 `silk_skirt_read_vertex_position(v)`
- 227 `silk_skirt_write_vertex_position(v, p)`
- 234 `silk_skirt_sample_collision_hull(sim, x, y, z)`
- 257 `silk_skirt_clear_collision_contact(sim)`
- 262 `silk_skirt_deposit_collision_contact(sim, x, y, z)`
- 300 `silk_skirt_resolve_collision(sim, p, pad)`
- 316 `silk_skirt_add_constraint_link(sim, a, b, stiffness)`
- 330 `silk_skirt_compute_mesh_normals(mesh)`
- 382 `silk_skirt_unwrap_angle(value, near_value)`
- 387 `silk_skirt_separate_panels(sim, mesh)`
- 457 `silk_skirt_create_hem_mesh(sim, mesh)`
- 508 `silk_skirt_update_hem_mesh(sim, outer, inner)`
- 564 `silk_skirt_create_waistband(mesh)`
- 599 `silk_skirt_calculate_waistband_top(nx, nz)`
- 605 `silk_skirt_calculate_waist_support(sim, y, nx, nz)`
- 612 `silk_skirt_calculate_fitted_waist_radius(sim, y, nx, nz)`
- 620 `silk_skirt_update_waistband(sim, outer, band)`
- 665 `silk_skirt_flush_vertex_range(opaque)`
- 685 `silk_skirt_flush_mesh(sim, scene)`
- 717 `silk_skirt_update_airflow(sim, time, strength)`
- 758 `silk_skirt_simulate_fixed_step(sim, dt, wind_time, wind_strength, stocking_active, stocking_held, stocking_origin, stocking_target)`
- 903 `silk_skirt_allocate_buffers(sim)`
- 934 `silk_skirt_create_constraint_links(sim)`
- 958 `silk_skirt_create_render_map(sim, mesh)`
- 992 `silk_skirt_init(scene, hull_radii, rest_positions)`
- 1085 `silk_skirt_destroy(scene)`
- 1126 `silk_skirt_begin_drag(scene, triangle, barycentric)`
- 1191 `silk_skirt_move_drag(scene, delta)`
- 1201 `silk_skirt_release_drag(scene)`
- 1211 `silk_skirt_update(scene, dt, wind_time, wind_strength, stocking_active, stocking_held, stocking_origin, stocking_target)`
- 1251 `silk_skirt_take_dirty(scene)`
**變數宣告（原始檔行號：識別字）**
- 30: a
- 31: b
- 32: rest_length
- 33: stiffness
- 38: index
- 39: origin
- 40: weight
- 45: rest
- 46: position
- 47: previous
- 48: calm_pose
- 49: mobility
- 50: hem
- 51: clearance
- 52: air_response
- 53: air_speed
- 54: flow_delay
- 55: exposure
- 56: links
- 57: link_count
- 58: render_ids
- 59: render_weights
- 60: render_clearance
- 61: render_rest
- 62: hull_radii
- 63: hull_contact
- 64: pins
- 65: pin_count
- 66: hem_angles
- 67: waist_angles
- 68: hem_turn
- 69: hem_rows
- 70: wind_x
- 71: wind_z
- 72: awake
- 73: accumulator
- 74: last_gust
- 75: grab_delta
- 76: pinch
- 77: dirty
- 78: gpu_dirty
- 79: initialized
- 82: silk_skirt_phases
- 113: t
- 119: r
- 125: r
- 131: r
- 147: r
- 153: length
- 167: h0, h1, left, right, a, b, w0, w1
- 190: h, t, q, m0, m1
- 223: p
- 241: az
- 242: fa
- 247: u, v
- 248: r00
- 249: r10
- 250: r01
- 251: r11
- 252: lo
- 253: hi
- 264: radial, az, r
- 265: ix, jy, j, i
- 266: norm
- 302: x
- 303: z
- 304: y
- 305: radial
- 306: padding
- 307: support
- 310: scale
- 318: link
- 319: d
- 332: i
- 341: ia, ib, ic
- 342: a
- 343: b
- 344: c
- 345: n
- 358: n
- 366: rows
- 369: a
- 370: b
- 371: n0
- 372: n1
- 373: n
- 389: col, pass
- 390: hem_segments
- 391: row_width
- 392: v
- 395: p
- 396: angle
- 402: p
- 403: angle
- 411: next
- 412: turn
- 413: space
- 414: overlap
- 423: end
- 426: lo
- 427: hi
- 434: seam
- 435: top
- 436: seam_y
- 437: ceiling
- 440: k
- 443: id
- 444: y
- 445: w
- 446: angle
- 447: radius
- 448: p
- 459: j, i, cursor
- 460: initial_count
- 461: appended_count
- 474: v
- 486: id
- 495: a
- 496: b
- 510: j, i
- 511: shell
- 514: v
- 515: inset
- 516: drop
- 517: row
- 518: lo
- 519: f
- 522: a
- 523: b
- 524: pa
- 525: pb
- 526: p
- 527: na
- 528: nb
- 529: n
- 530: rz, radial, turn, len, down
- 558: sim
- 559: vertices
- 560: begin
- 561: end
- 566: i, j, cursor
- 577: v
- 586: a
- 587: b
- 601: front
- 607: skin
- 608: layers
- 614: radius
- 615: chord
- 622: i, j
- 625: source
- 626: p
- 631: t
- 632: v
- 633: turn
- 634: inside
- 637: source
- 638: p, q
- 639: z
- 640: radius
- 641: nx, nz, y, cut, below, continued, support, along, ease, thickness, fitted, result
- 667: job
- 668: sim
- 669: a
- 672: q
- 673: p
- 676: id
- 677: w
- 691: jobs
- 692: vertices
- 693: i, submitted
- 719: phase
- 720: cycle
- 721: i
- 722: peak
- 729: heading
- 736: x
- 737: z
- 738: along
- 739: radius
- 746: t
- 747: envelope
- 751: speed
- 767: windy
- 768: forced
- 769: a, iteration, q
- 770: damping
- 782: h, memory, fx, fy, fz
- 783: speed
- 784: p, previous, velocity, acceleration
- 785: row, col, left, right, up, down
- 801: tx
- 802: sy
- 803: normal
- 804: relative
- 805: normal_speed, pressure, drag, inverse_density, lift, rx, rz, outward
- 824: dx
- 825: dz
- 826: reach
- 827: influence
- 836: k
- 849: reverse
- 852: e
- 853: link
- 854: a0, b0
- 855: wa, wb, w
- 856: delta
- 857: len, correction
- 873: pin
- 874: id
- 875: w
- 876: target
- 887: remaining
- 888: previous
- 889: mix
- 905: hull_count
- 906: render_count
- 936: j, i
- 941: a
- 960: id
- 963: vertex
- 964: across
- 965: sector
- 966: phase
- 967: k
- 968: fx, fy, t
- 969: j, col
- 994: sim
- 995: j, i, a
- 996: total_area
- 1007: hull_count
- 1014: id
- 1015: v
- 1016: p
- 1028: row
- 1029: col
- 1030: left
- 1031: right
- 1032: up
- 1033: down
- 1034: tx
- 1035: sy
- 1040: mean_area
- 1043: row, col
- 1044: left
- 1046: right
- 1047: up
- 1048: down
- 1049: tx
- 1050: sy
- 1051: area
- 1087: sim
- 1128: sim
- 1129: attachment
- 1130: anchor
- 1131: total, best
- 1132: nearest, a, k, q
- 1141: vertex
- 1146: id
- 1162: d2
- 1171: pin
- 1179: pin
- 1193: sim
- 1203: sim
- 1220: sim
- 1227: t
- 1233: p
- 1253: sim
- 1254: dirty
**巨集／enum 常數／結構或 cbuffer 型別**
`SILK_SKIRT_SECTORS`、`SILK_SKIRT_PHASES`、`SILK_SKIRT_SIMULATION_U (SILK_SKIRT_SECTORS * SILK_SKIRT_PHASES)`、`SILK_SKIRT_SIMULATION_V`、`SILK_SKIRT_SIMULATION_NODE_COUNT (SILK_SKIRT_SIMULATION_U * (SILK_SKIRT_SIMULATION_V + 1u)`、`SILK_SKIRT_RENDER_MESH_U`、`SILK_SKIRT_RENDER_MESH_V`、`SILK_SKIRT_RENDER_MESH_STRIDE (SILK_SKIRT_RENDER_MESH_U + 1u)`、`SILK_SKIRT_COLLISION_HULL_Y`、`SILK_SKIRT_COLLISION_HULL_A`、`SILK_SKIRT_COLLISION_HULL_STRIDE (SILK_SKIRT_COLLISION_HULL_A + 1u)`、`SILK_SKIRT_COLLISION_HULL_MIN_Y`、`SILK_SKIRT_COLLISION_HULL_MAX_Y`、`SILK_SKIRT_CENTER_Z (-.048f)`、`SILK_SKIRT_TAU`、`SILK_SKIRT_FIXED_TIME_STEP (1.0f / 90.0f)`、`SILK_SKIRT_WAISTBAND_ROWS`、`SILK_SKIRT_WAISTBAND_STRIDE`、`SilkSkirtLink`、`SilkSkirtPin`、`SilkSkirtSim`、`SilkSkirtFlushJob`、`(anonymous)`

### `src/skirt.h`

**函數定義（原始檔行號）**
- 無
**變數宣告（原始檔行號：識別字）**
- 無
**巨集／enum 常數／結構或 cbuffer 型別**
`SILK_SKIRT_H`

### `src/stitch.c`

**函數定義（原始檔行號）**
- 31 `silk_stitch_compute_hash(x, y, z)`
- 40 `silk_stitch_compare_edges(left, right)`
- 50 `silk_stitch_compare_faces(left, right)`
- 64 `silk_stitch_get_or_create_node(scene, table, mask, particle, node_count)`
- 103 `silk_stitch_build_topology(scene)`
- 290 `silk_stitch_build(scene)`
- 297 `silk_stitch_end_patch(scene)`
- 312 `silk_stitch_begin_patch(scene, particle_index, contact)`
- 371 `silk_stitch_destroy(scene)`
**變數宣告（原始檔行號：識別字）**
- 13: x
- 14: y
- 15: z
- 16: node
- 21: a
- 22: b
- 27: node
- 28: face
- 33: h
- 42: a
- 43: b
- 52: a
- 53: b
- 67: p
- 68: x
- 69: y
- 70: z
- 71: slot
- 82: id
- 105: vertex_count
- 106: index_count
- 107: hash_capacity, mask, node_count, edge_count, unique_edges
- 108: face_ref_count, i, cursor
- 109: table
- 110: edges
- 111: face_refs
- 112: degree, write
- 139: a
- 140: b
- 141: c
- 142: na, nb, nc
- 143: pair
- 156: k
- 158: x, y
- 163: temp
- 205: a
- 206: b
- 207: c
- 213: k
- 215: id
- 299: i
- 314: seen
- 315: queue
- 316: head, tail, anchor
- 317: result
- 334: id
- 335: node
- 336: sample
- 337: dx
- 338: dy
- 339: dz
- 340: distance
- 341: k
- 347: remain
- 353: other
**巨集／enum 常數／結構或 cbuffer 型別**
`SILK_STITCH_INVALID`、`SILK_STITCH_PATCH_RADIUS_X`、`SILK_STITCH_PATCH_RADIUS_Y`、`SILK_STITCH_PATCH_TOP`、`SilkStitchHashEntry`、`SilkStitchEdge`、`SilkStitchFaceRef`

### `src/stitch.h`

**函數定義（原始檔行號）**
- 無
**變數宣告（原始檔行號：識別字）**
- 無
**巨集／enum 常數／結構或 cbuffer 型別**
`SILK_STITCH_H`

### `src/win32_app.c`

**函數定義（原始檔行號）**
- 6 `silk_win32_clamp_float(value, lo, hi)`
- 11 `silk_win32_window_proc(window, message, wparam, lparam)`
- 139 `silk_win32_create_window(app)`
- 173 `silk_win32_set_executable_directory()`
**變數宣告（原始檔行號：識別字）**
- 13: app
- 17: create
- 33: x
- 34: y
- 71: x
- 72: y
- 141: wc
- 142: rect
- 143: style
- 144: class_name
- 176: path
- 177: length
- 178: attributes
- 179: i
**巨集／enum 常數／結構或 cbuffer 型別**
無

### `src/wool.c`

**函數定義（原始檔行號）**
- 21 `silk_wool_generate_random(random)`
- 27 `silk_wool_clamp_channel(value)`
- 36 `silk_wool_blend_pixel(pixels, x, y, coverage, color)`
- 51 `silk_wool_copy_stroke(pixels, points, radius, offset_x, offset_y, color)`
- 120 `silk_wool_draw_fibre(pixels, x, y, dx, dy, bend, width, color)`
**變數宣告（原始檔行號：識別字）**
- 12: x
- 13: y
- 18: state
- 38: pixel
- 39: c
- 58: min_x, max_x
- 59: min_y, max_y
- 60: left, right, top, bottom, x, y
- 61: i
- 87: nearest
- 88: px
- 89: py
- 92: ax, ay
- 93: dx, dy
- 94: length_squared
- 95: t
- 96: qx, qy, ex, ey, distance_squared
- 111: distance
- 112: coverage
- 123: points
- 124: offsets_x, offsets_y
- 125: count_x, count_y
- 126: margin
- 127: control_x
- 128: control_y
- 129: i
- 133: t
- 134: inverse
- 149: j
- 157: pixels
- 158: random
- 159: tau
- 160: x, y, n
- 168: u
- 169: v
- 170: warp
- 171: weft
- 172: over
- 173: crown
- 174: mottle
- 175: index
- 186: px
- 187: py
- 190: angle
- 191: proud
- 192: random_length
- 193: length
- 194: dx
- 195: dy
- 196: bend
- 197: color
- 198: width
**巨集／enum 常數／結構或 cbuffer 型別**
`SILK_WOOL_SIZE`、`SILK_WOOL_BYTES (SILK_WOOL_SIZE * SILK_WOOL_SIZE * 4u)`、`SILK_WOOL_CURVE_STEPS`、`SilkWoolPoint`、`SilkWoolRandom`

### `src/wool.h`

**函數定義（原始檔行號）**
- 無
**變數宣告（原始檔行號：識別字）**
- 無
**巨集／enum 常數／結構或 cbuffer 型別**
`SILK_WOOL_H`

### `tests/resource_test.c`

**函數定義（原始檔行號）**
- 4 `silk_test_texture(name, texture, srv, expected_width, expected_height)`
- 31 `main()`
**變數宣告（原始檔行號：識別字）**
- 10: desc
- 33: renderer
- 34: requested
- 35: obtained
- 36: hr
- 37: error
- 38: success
**巨集／enum 常數／結構或 cbuffer 型別**
無

### `tests/stitch_test.c`

**函數定義（原始檔行號）**
- 5 `silk_test_stitch_report_failure(message)`
- 11 `main()`
**變數宣告（原始檔行號：識別字）**
- 13: scene
- 14: contact
- 15: indices
- 16: particles
- 17: shared
**巨集／enum 常數／結構或 cbuffer 型別**
無

### `tests/wool_test.c`

**函數定義（原始檔行號）**
- 10 `main()`
**變數宣告（原始檔行號：識別字）**
- 12: first
- 13: second
- 14: i
- 15: proud_pixels
- 33: pixel
**巨集／enum 常數／結構或 cbuffer 型別**
`WOOL_SIZE`、`WOOL_CHANNELS`、`WOOL_BYTES (WOOL_SIZE * WOOL_SIZE * WOOL_CHANNELS)`

### `tools/shadercheck.c`

**函數定義（原始檔行號）**
- 16 `silk_shadercheck_validate_skirt_input_layout(test, bytecode)`
- 71 `silk_shadercheck_compile_shader_case(test)`
- 119 `silk_shadercheck_resolve_shader_directory(directory)`
- 143 `main()`
**變數宣告（原始檔行號：識別字）**
- 11: file
- 12: entry
- 13: target
- 18: semantics
- 19: formats
- 21: offsets
- 22: elements
- 23: feature_level
- 24: device
- 25: context
- 26: layout
- 27: hr
- 28: i
- 73: code
- 74: errors
- 121: executable
- 122: candidate
- 123: separator
- 124: length
- 125: resolved
- 156: directory
- 157: path
- 158: test
- 159: i
**巨集／enum 常數／結構或 cbuffer 型別**
`COBJMACROS`、`SilkShaderCase`

### `shaders/cloth_cs.hlsl`

**函數定義（原始檔行號）**
- 68 `PatchWeight(id, anchorLeg)`
- 107 `StitchNodeNormal(nodeId, particleId)`
- 159 `CSMain(dispatchId)`

**變數宣告（原始檔行號：識別字）**
- 3: position
- 4: velocity
- 5: rest
- 9: representative
- 10: adjacentOffset
- 11: adjacentCount
- 12: faceOffset
- 13: faceCount
- 14: copyCount
- 15: weight
- 16: loadWeight
- 20: a
- 21: b
- 22: c
- 24: SourceParticles
- 25: StitchNodes
- 26: StitchParticleNode
- 27: StitchAdjacency
- 28: StitchFaces
- 29: DestinationParticles
- 33: gDt
- 34: gTime
- 35: gWindStrength
- 36: gDragStrength
- 37: gParticleCount
- 38: gGridU
- 39: gGridV
- 40: gGridStride
- 41: gDragEnabled
- 42: gDragIndex
- 43: gDragX
- 44: gDragY
- 45: gDragZ
- 46: gStiffness
- 47: gPad0
- 48: gPad1
- 49: gDragOriginX
- 50: gDragOriginY
- 51: gDragOriginZ
- 52: gPad2
- 53: gDragU
- 54: gDragV
- 55: gDragRadius
- 56: gPad4
- 57: gStitchPatchEnabled
- 58: gStitchPad
- 61: TAU
- 62: SADDLE_ANGLE
- 63: SADDLE_START_ROW
- 64: SADDLE_U
- 65: SADDLE_V
- 66: TORSO_HEIGHT
- 70: leg
- 71: local
- 72: cols
- 73: row
- 74: column
- 79: chartColumn
- 80: u
- 81: deltaU
- 86: radius
- 87: circumference
- 88: reach
- 92: dx
- 93: dy
- 94: normalizedDistance
- 98: a
- 99: side
- 100: theta
- 110: across
- 111: vertical
- 112: normal
- 116: i
- 119: a
- 120: b
- 121: c
- 127: local
- 128: row
- 129: column
- 130: base
- 131: leftColumn
- 132: rightColumn
- 133: left
- 134: right
- 135: down
- 136: up
- 143: local
- 144: row
- 145: column
- 146: base
- 147: left
- 148: right
- 149: down
- 150: up
- 155: lengthSquared
- 161: id
- 175: nodeId
- 193: displacement
- 194: neighbourCoupling
- 195: k
- 197: adjacentId
- 203: target
- 206: normal
- 207: normalLoad
- 208: lift
- 209: slide
- 210: shear
- 211: outward
- 214: damping
- 215: force
- 216: velocity
- 217: nextPosition
- 224: legParticleCount
- 231: anchorLeg
- 232: weight
- 241: local
- 242: cols
- 243: row
- 244: column
- 245: chartColumn
- 246: base
- 247: leftColumn
- 248: rightColumn
- 249: left
- 250: right
- 251: down
- 252: up
- 254: restP
- 255: displacement
- 256: neighbourCoupling
- 258: otherDisplacement
- 285: target
- 288: damping
- 289: force
- 290: velocity
- 291: nextPosition
- 293: restAcross
- 294: restVertical
- 295: surfaceNormal
- 296: signedOffset
- 300: inward

**巨集／enum 常數／結構或 cbuffer 型別**
`Particle`、`StitchNode`、`StitchFace`、`ClothParameters`

### `shaders/skirt.hlsl`

**函數定義（原始檔行號）**
- 27 `SkirtVSMain(input)`
- 38 `PileVSMain(input)`
- 48 `band(phase)`
- 54 `hash(p)`
- 61 `noise(p)`
- 71 `bell(x, center, radius)`
- 77 `keyLight()`
- 82 `sightLine()`
- 87 `tailoredDye(uv, original)`
- 92 `pileUV(cloth)`
- 98 `flannel(dye, chart, normal, pile, occlusion)`
- 124 `SkirtPSMain(input, frontFace)`
- 148 `HemPSMain(input, frontFace)`
- 160 `WaistbandPSMain(input, frontFace)`
- 174 `PilePSMain(input, frontFace)`

**變數宣告（原始檔行號：識別字）**
- 3: gMvp
- 4: gWorld
- 5: gCamera
- 6: gTint
- 9: gWool
- 10: gWoolSampler
- 14: position
- 15: normal
- 16: uv
- 21: position
- 22: worldPosition
- 23: normal
- 24: uv
- 29: output
- 30: worldPosition
- 44: TAU
- 45: DARK_YARN
- 46: LIGHT_RIBBON
- 50: width
- 63: i
- 64: f
- 66: a
- 67: b
- 73: t
- 100: uv
- 101: fibres
- 102: slope
- 105: across
- 106: along
- 107: n
- 108: loft
- 109: marl
- 110: azimuth
- 111: tufts
- 112: lambert
- 113: facing
- 114: light
- 116: grazing
- 117: pale
- 118: wool
- 126: normal
- 129: d
- 130: p
- 131: width
- 132: ribbon
- 134: selvage
- 135: groove
- 136: ao
- 137: base
- 138: trim
- 139: color
- 140: ribbonEdge
- 150: normal
- 153: dye
- 154: bound
- 155: turn
- 156: color
- 162: y
- 163: stitch
- 164: normal
- 167: dye
- 168: cloth
- 176: normal
- 179: uv
- 180: fibre
- 181: width
- 182: edge
- 183: alpha
- 186: d
- 187: ribbon
- 188: dye
- 189: diffuse

**巨集／enum 常數／結構或 cbuffer 型別**
`Camera`、`VSInput`、`VSOutput`

### `shaders/solid.hlsl`

**函數定義（原始檔行號）**
- 40 `VSMain(input)`
- 52 `keyLight()`
- 57 `edgeLight()`
- 62 `sightLine(worldPosition)`
- 67 `bell(x, center, width)`
- 73 `safeNormalize(value, fallback)`
- 116 `skinReflection(N, V, L, roughness)`
- 130 `illuminateSkin(skin, worldPosition, contact, cavity)`
- 158 `lightTorso(color, N)`
- 166 `PSMain(input)`

**變數宣告（原始檔行號：識別字）**
- 3: gMvp
- 4: gWorld
- 5: gCamera
- 6: gTint
- 9: gDermis
- 10: gGrain
- 11: gPhoto
- 12: gSkinSampler
- 16: position
- 17: normal
- 18: uv
- 19: detail
- 24: position
- 25: worldPosition
- 26: normal
- 27: uv
- 28: detail
- 33: color
- 34: normal
- 35: roughness
- 38: TAU
- 42: output
- 43: worldPosition
- 69: q
- 75: lengthSquared
- 82: width, height
- 83: azimuth
- 84: coord
- 85: wide
- 86: field, broad, grainSample
- 87: ridge, slope, texel
- 88: blood, pigment, follicle
- 89: albedo, tangent, bitangent
- 90: skin
- 118: H
- 119: nl
- 120: nv
- 121: nh
- 122: a2
- 123: d
- 124: distribution
- 125: visibility
- 126: fresnel
- 132: N
- 133: V
- 134: L
- 135: H
- 136: nl
- 137: direct
- 138: facing
- 139: scatter
- 140: color
- 141: nh
- 142: specular
- 148: fill
- 151: backLamp
- 152: wrap
- 153: reflected
- 160: windowLight
- 168: N
- 169: V
- 170: y
- 171: angle
- 172: front
- 173: color
- 177: side
- 178: medial
- 179: kneeY
- 180: dy
- 181: blushWidth
- 182: blush
- 183: innerThigh
- 184: backKnee
- 185: warmth
- 186: golden
- 187: skinOffset
- 188: skin
- 189: photoUV
- 190: photoDetail
- 192: hollow
- 194: highThigh
- 195: innerContact
- 199: pelvicU
- 200: hip
- 208: pelvicU
- 209: hip
- 213: waist
- 221: dy
- 222: dx
- 223: frontNavel
- 224: hollow
- 225: lidY
- 226: innerFold
- 227: warmth
- 228: golden
- 229: skin

**巨集／enum 常數／結構或 cbuffer 型別**
`Camera`、`VSInput`、`VSOutput`、`SkinLayer`

### `shaders/stocking.hlsl`

**函數定義（原始檔行號）**
- 42 `ResolveStitchNormal(particleId, fallback)`
- 91 `VSMain(input)`
- 159 `hash21(p)`
- 165 `noise2(p)`
- 172 `band(phase)`
- 177 `knitDetail(uv)`
- 191 `stripReflection(L, V, N, wale, course, width, lengthwise)`
- 197 `keyLight()`
- 201 `edgeLight()`
- 205 `sightLine(worldPosition)`
- 209 `seatCavity(p)`
- 214 `seatContact(p, normal)`
- 225 `PSMain(input)`

**變數宣告（原始檔行號：識別字）**
- 3: gMvp
- 4: gWorld
- 5: gCamera
- 10: position
- 11: velocity
- 12: rest
- 16: representative
- 17: adjacentOffset
- 18: adjacentCount
- 19: faceOffset
- 20: faceCount
- 21: copyCount
- 22: weight
- 23: loadWeight
- 27: a
- 28: b
- 29: c
- 33: restWale
- 34: riseWeave
- 36: gParticles
- 37: gParticleStitchNodes
- 38: gStitchNodes
- 39: gStitchFaces
- 40: gStockAttributes
- 44: nodeId
- 50: normal
- 51: i
- 54: a
- 55: b
- 56: c
- 59: lengthSquared
- 63: GRID_U
- 64: GRID_V
- 65: GRID_COLS
- 66: GRID_STRIDE
- 67: LEG_PARTICLE_COUNT
- 68: SADDLE_U
- 69: SADDLE_V
- 70: SADDLE_COLS
- 71: SADDLE_STRIDE
- 72: TAU
- 73: DENIER
- 77: uv
- 78: vertexId
- 82: position
- 83: worldPosition
- 84: normal
- 85: wale
- 86: uv
- 87: elongation
- 88: riseChart
- 93: o
- 94: id
- 97: local
- 98: row
- 99: col
- 100: leftId
- 101: rightId
- 102: downId
- 103: upId
- 105: across
- 106: vertical
- 107: normal
- 110: wp
- 120: local
- 121: row
- 122: col
- 123: base
- 124: leftCol
- 125: rightCol
- 126: leftId
- 127: rightId
- 128: downId
- 129: upId
- 131: pos
- 132: left
- 133: right
- 134: down
- 135: up
- 136: restLeft
- 137: restRight
- 138: restDown
- 139: restUp
- 140: across
- 141: vertical
- 142: restAcross
- 143: restVertical
- 144: stretchU
- 145: stretchV
- 146: normal
- 149: wp
- 167: i, f
- 174: width
- 179: yarn
- 180: knit
- 181: footprint
- 182: resolved
- 183: course
- 184: needle
- 185: yarnPath
- 186: filament
- 187: slub
- 188: wale
- 193: H
- 194: slope
- 216: ax
- 217: foldY
- 218: span
- 219: contact
- 227: N
- 228: V
- 229: facing
- 230: detail
- 233: knit, loops, slub, wale
- 234: pull
- 235: retained
- 236: base
- 237: density
- 239: Nlight
- 240: dpdx, dpdy
- 241: du, dv
- 242: tangent
- 245: W
- 246: restAxis
- 247: relaxed
- 250: T
- 251: softbox
- 252: rimBox
- 253: soft
- 254: silk
- 255: rim
- 256: grazing
- 257: dye
- 258: C
- 264: rib
- 267: stretchedKnit
- 268: thinSheet
- 272: glints
- 273: gloss
- 277: hem

**巨集／enum 常數／結構或 cbuffer 型別**
`Camera`、`Particle`、`StitchNode`、`StitchFace`、`StockAttribute`、`VSInput`、`VSOutput`

## C 公開／模組標頭的函數宣告

下列為標頭原型（定義位置另見各 `.c` 清單），以利由介面追蹤實作：

- `src/app.h`：`silk_win32_create_window`、`silk_win32_set_executable_directory`
- `src/geometry.h`：`silk_scene_build`、`silk_scene_destroy`、`silk_waist_radius`
- `src/jobs.h`：`silk_jobs_init`、`silk_jobs_submit`、`silk_jobs_wait`、`silk_jobs_shutdown`
- `src/renderer.h`：`silk_renderer_init`、`silk_renderer_destroy`、`silk_renderer_resize`、`silk_renderer_draw`、`silk_renderer_pick_surface`、`silk_renderer_skirt_drag_delta`、`silk_renderer_pick_particle`、`silk_renderer_drag_target`
- `src/renderer_internal.h`：`silk_update_camera`、`silk_upload_dynamic_mesh`
- `src/resources.h`：`silk_resources_load_skin_textures`、`silk_resources_release_skin_textures`
- `src/scene_internal.h`：`silk_prepare_arch_offsets`、`silk_build_body`、`silk_build_stockings`、`silk_build_skirt`、`silk_build_stock_attributes`
- `src/skirt.h`：`silk_skirt_init`、`silk_skirt_destroy`、`silk_skirt_update`、`silk_skirt_begin_drag`、`silk_skirt_move_drag`、`silk_skirt_release_drag`、`silk_skirt_take_dirty`
- `src/stitch.h`：`silk_stitch_build`、`silk_stitch_begin_patch`、`silk_stitch_end_patch`、`silk_stitch_destroy`

## 原始頁面與原生專案流程對照（本次清冊基準）

### `silk.html` 的完整頁面結構

本次讀取的檔案 blob：`3d303ec2fd11c47990f9ad715b72a2d09ec246ec`（1,935,711 bytes；43,937 行）。頁面包含 6 個 script 區塊：

1. 第 0 個 inline script 約 956 KB：打包的 Three.js 函式庫，識別字高度壓縮，不當作產品邏輯或命名範本。
2. 第 1 個 inline script 約 8 KB：`createTextiles(renderer)` 與多個 canvas 生成器，程序化產生織物／花紋材質。
3. 第 2 個 inline script 約 573 KB：身體與服裝幾何、曲線取樣、腿部／絲襪網格、針織法線、腰頭／裙裝結構，以及裙裝布料的接觸、風場與固定時間步進。
4. 第 3 個 inline script 約 367 KB：使用者輸入、相機與 ray picking、手部姿態、抓取／拖曳、絲襪和裙裝物理、顯示更新與 `animate` 主迴圈；也包含本專案明確排除的撕裂／破洞／修補和音樂流程。
5. 第 4 個 inline script 是 Cloudflare challenge iframe 注入程式，不是應用程式邏輯。
6. 第 5 個 script 是 Cloudflare Web Analytics beacon，屬外部遙測，不是應用程式邏輯。

DOM 由 `stage`／`scene` 等畫布與互動區域構成，另有材料面板、裙裝／絲襪頁籤、縮放、沉浸模式、提示及互動按鈕。介面中存在 denier／elastic／condition 等顯示元素；專案要求已將材質固定為墨黑 120D 預設彈性、短裙維持預設樣式，故不能把原頁面完整材料選項直接移植為可調設定。

### 原始頁面主要資料流程

- **材質建立**：`createTextiles` 以 canvas 2D 繪製並產生織物紋理，供 Three.js 材質使用。
- **人體／服裝形狀**：`sampleCurve`／`sampleProfile` 對 profile rows 做分段曲線取樣；`tightsGeometry` 用腿部參數化網格建立絲襪形狀，`createLeg` 建立腿部皮膚與布料 mesh；另有軀幹、骨盆、saddle／rise 與裙裝幾何流程。
- **互動定位**：`hitCloth` 依射線與多個 mesh 的交集選取最近表面；`beginGrab`／`legPatch`／`risePatch` 根據三角形命中與 barycentric 權重定位抓取／補丁區域；手部姿態由 `poseHand` 更新。
- **動態更新**：`physics` 更新絲襪抓取／張力狀態；裙裝以 `step`、`collide`、`updateAir` 等流程處理布料步進、碰撞和風；`setLegPose`、`tickReflex`、`settleReflex` 更新腿部形變反應；`updateMeshStrain` 計算網格局部伸長／張力狀態。
- **畫面循環**：`animate` 由 requestAnimationFrame 驅動畫面，整合時間步進、互動狀態、姿態與渲染更新；`positionCamera` 將相機限制在原頁面設定的視野範圍。

### 與 native D3D11 專案目前的對應關係

| 原頁面責任 | native 專案位置／實作責任 | 本階段判讀 |
|---|---|---|
| 三維場景與 mesh 建立 | `src/geometry.c`、`src/scene.c` | CPU 建立身體、絲襪、裙裝及 stitch 衍生資料；不是直接複製 Three.js mesh 建構方式 |
| 人體／絲襪 profile 與幾何 | `silk_*_point`、`silk_build_body`、`silk_build_stockings` 等 | 幾何流程有對應責任，細節等價仍須按取樣、網格拓撲、法線與尺寸逐項比對 |
| 相機與場景渲染 | `src/renderer.c`、`src/renderer_draw.c` | 改由 D3D11 device/context、buffer、shader 與 draw/dispatch 流程承擔 |
| 原頁面 picking／拖曳 | `src/renderer_pick.c`、`src/main.c`、`src/win32_app.c` | 原生射線三角形拾取並將輸入狀態傳至模擬／renderer |
| 物理／裙裝 | `src/skirt.c`、`src/jobs.c` | CPU skirt simulation 與工作佇列；須驗證步長、約束、碰撞、風場及拖曳行為 |
| GPU 布料／絲襪更新 | `shaders/cloth_cs.hlsl`、`src/renderer_draw.c` | D3D11 compute shader 更新粒子資料；需以 dispatch、buffer ping-pong、同步和數值規則核驗 |
| 材質／貼圖 | `src/resources.c`、`shaders/*.hlsl`、`textures/` | WIC 載入貼圖並由 HLSL 著色；不是原頁面 canvas 材質系統的一比一移植 |
| 多執行緒 | `src/jobs.c`、`src/scene.c`、`src/skirt.c` | CPU 工作佇列服務建構／更新工作；GPU command 執行仍由 D3D11 context 所有權與 driver threading capability 限制 |

### 專案範圍限制（不從原頁面回灌）

本分支清冊中雖會列出目前原始碼仍存在的 stitch／patch／skirt 功能，但不能因此增加使用者已排除的功能。尤其原頁面中的 `tear`、`undoTear`、`repair`、`drawLadders`、`playMusic`、設置列表及可調彈性／denier UI，不構成本專案的移植目標。絲襪拉動手模型亦非必要；保留抓取／拖曳能力即可。
