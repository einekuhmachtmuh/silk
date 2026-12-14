# 原始碼變數與函數清冊

> 基準：`native-d3d11-foundation` 的 commit [20b62fff62f49058e975b71fa72570677c15b687](https://github.com/einekuhmachtmuh/silk/commit/20b62fff62f49058e975b71fa72570677c15b687)（2026-12-14）。
> 本文件只盤點該 commit 中的程式碼與建置描述；**不解析或列入 `silk.html`**。行號以該 commit 原始檔為準。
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
> | Python | `scripts/format_html.py` |
> | Shell | `scripts/build.sh` |
> | Makefile | `Makefile` |
> | YAML | `.github/workflows/windows-ucrt.yml`（CI 欄位及 expression） |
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
- 62 `clampf_s(x, a, b)`
- 66 `smooth_s(a, b, x)`
- 71 `gauss_s(x, c, w)`
- 76 `v3(x, y, z)`
- 81 `sub3(a, b)`
- 85 `cross3(a, b)`
- 89 `normalize3(v)`
- 101 `normalize3_zero(v)`
- 114 `curve_sample(rows, count, x, column)`
- 168 `sample_profile(y, c)`
- 172 `half_depth(y)`
- 176 `torso_section(y, width, front, back)`
- 182 `pelvic_surface(y, sn, cs)`
- 208 `half_pelvis(y, side, sn, cs)`
- 221 `stance_height(y, side)`
- 225 `adductor_width(y, medial, c)`
- 231 `leg_center(y, side, x, z)`
- 239 `thigh_surface(u, v, side)`
- 326 `silk_leg_azimuth(u, side)`
- 331 `silk_cut_height(theta)`
- 336 `silk_saddle_floor(f)`
- 349 `silk_arch_compare(a, b)`
- 366 `silk_gluteal_fold(ax)`
- 370 `silk_prepare_arch_offsets()`
- 433 `silk_leg_point(u, v, side, gap)`
- 512 `silk_course_offset(theta)`
- 518 `silk_course_height(h, offset)`
- 522 `silk_rise_height(h)`
- 526 `silk_brief_waist(theta)`
- 533 `silk_inguinal_recess(x, y)`
- 540 `silk_saddle_rail(theta, side, y)`
- 552 `silk_tights_form(theta, side, y)`
- 556 `silk_saddle_normal(theta, y, ny, nz)`
- 588 `silk_tights_support(theta, side, y)`
- 624 `silk_tights_point(u, v, side)`
- 638 `silk_saddle_section(theta, y)`
- 662 `silk_set_particle(p, v)`
- 670 `silk_abdomen_azimuth(u)`
- 676 `silk_abdomen_point(u, v)`
- 713 `silk_body_point(opaque, u, v)`
- 736 `silk_waist_fit(y)`
- 740 `silk_skirt_sample(field, x, y, z)`
- 754 `silk_build_skirt_hull(ctx)`
- 892 `silk_waist_radius(y, nx, nz)`
- 903 `silk_waist_support(ctx, y, nx, nz)`
- 910 `silk_fitted_waist_radius(ctx, y, nx, nz)`
- 916 `silk_fold_pleat(phase, column)`
- 930 `silk_skirt_point(opaque, u, v)`
- 963 `silk_mesh_append(mesh, uc, vc, point, context)`
- 1009 `silk_mesh_compute_normals(mesh)`
- 1039 `silk_build_body(arg)`
- 1082 `silk_build_skirt(arg)`
- 1110 `silk_build_stock_attributes(scene)`
- 1248 `silk_build_stockings(arg)`
**變數宣告（原始檔行號：識別字；包含函數區域變數及結構成員）**
- 13: kind
- 14: side
- 17: profile
- 25: torso_sections
- 39: thigh_arch
- 68: t
- 73: q
- 78: p
- 91: q
- 103: q
- 117: slope0, slope1, h, t, q, da, db, w0, w1, h0, h1, left, right
- 184: width, frontZ, backZ, x, ax, mid, depth, front, back, shaped, height, seat, cheek, groove, sacrum, backArc
- 185: iliac
- 206: y
- 210: theta
- 213: phi
- 217: z, anterior
- 227: gap
- 228: q
- 233: bend, support
- 241: y, a, s, c, medial
- 242: rx, rz, cx, cz, anterior, posterior
- 243: joint, height, halfFace, capRadius, facet, recess, quad, tibialRidge, thighPlane
- 244: calfHeads, hamstrings, popliteal, calf, condyle
- 245: point, upper
- 246: blend, saddle, medialJoin, toSeat, toBelly, depthBlend, upperVolume, front, apron, underturn
- 296: influence
- 297: upperX
- 303: turn
- 315: leg_opening
- 328: a
- 333: degrees
- 342: arch_center_y, arch_center_z
- 343: arch_offsets
- 344: arch_offsets_ready
- 347: angle, radius
- 351: x, y
- 354: seat_sections
- 372: contour
- 373: i, k
- 378: theta
- 379: y
- 380: u
- 381: p
- 382: z, h
- 383: angle
- 384: radius
- 389: f
- 390: theta
- 391: y
- 392: u
- 393: p
- 394: z, h
- 395: angle
- 396: radius
- 401: theta
- 402: y
- 403: u
- 404: p
- 405: z, h
- 406: angle
- 407: radius
- 413: angle, old, depth, radius
- 422: span
- 423: t
- 435: p
- 436: y
- 439: h, z, r
- 442: coord
- 445: offset
- 446: influence
- 454: cosine, ax, h
- 455: front
- 459: cx, cz, dx, dh, thigh, belly, overlap, skin
- 471: under_seam
- 472: rear
- 476: section_y
- 477: peak
- 478: inset
- 479: breadth
- 480: medial
- 482: target
- 489: ax, fold_y
- 490: span
- 491: back
- 492: turn
- 497: cx, cz, medial
- 498: sewn
- 499: dx, dz, r
- 514: angle, end
- 515: cut
- 528: t
- 529: f, front, back
- 535: ax, height
- 536: reach
- 537: width
- 544: u
- 548: phi
- 558: d
- 559: front
- 560: angle
- 561: along
- 564: a
- 565: b
- 570: a
- 571: b
- 575: len
- 590: d
- 591: p
- 592: across
- 593: up
- 594: n
- 598: medial, ax, cut, ny, nz
- 599: seam
- 604: seam
- 610: anterior
- 611: over
- 626: theta
- 627: h
- 628: y
- 635: a, b
- 636: ny, nz, bow, relief, width
- 640: s
- 641: ny, nz, d, u
- 642: across, up, n
- 644: a
- 645: b
- 646: width
- 652: slope
- 653: limit
- 654: bow
- 656: ny
- 657: nz
- 658: relief
- 664: position
- 665: position
- 666: position
- 667: position
- 668: velocity
- 672: signed_u, absolute
- 673: angle
- 678: angle, sn, cs, y
- 679: width, front, back, x, pz, dy, dx, front_weight, relief, ax, rise, belly
- 680: rectus, midline, tendinous, oblique, furrow, abdominal_plane, pocket_width
- 681: hollow, lid_y, hood, lower_fold
- 715: ctx
- 720: start
- 721: finish
- 722: a
- 723: y
- 734: radii, hanging
- 742: center_z
- 743: fy
- 745: az
- 746: fa
- 747: i
- 748: u, v
- 749: k
- 750: lo
- 751: hi
- 757: rings, liners
- 758: supports, sn, cs
- 759: a, k, i
- 760: dy
- 761: radii
- 762: hanging
- 767: angle
- 773: y
- 774: t
- 777: side, leg
- 783: u
- 784: h
- 785: r
- 788: p
- 810: best
- 813: e
- 816: p
- 817: q
- 826: hull, surface, liner
- 829: dot
- 836: e
- 839: p, q
- 840: px, pz, dx, dz
- 841: det
- 844: t
- 855: e
- 858: p, q
- 859: px, pz, dx, dz
- 860: det
- 863: t
- 871: bridge
- 873: padding
- 874: radii
- 877: radii
- 886: slope
- 887: hanging
- 889: hanging
- 894: width, front, back, depth, offset, a, b, disc
- 905: skin
- 906: layers
- 907: top
- 912: r, span
- 913: chord
- 918: folds
- 932: ctx
- 933: sector, f
- 934: amount
- 935: phase
- 936: base, drop
- 938: a
- 939: sx, cz
- 941: panel_sag
- 942: hip_curve, width
- 943: depth
- 944: radius, nx, nz
- 945: front
- 946: waist_top
- 947: seam_y
- 948: hem_balance
- 949: y
- 951: support
- 952: lip
- 953: gutter
- 954: valley
- 955: available
- 956: separation
- 957: r
- 958: fitted
- 965: rows, cols, count, ic, base
- 966: vertices
- 967: indices
- 968: i, j, k
- 972: vertices
- 974: indices
- 977: vertices
- 978: indices
- 982: u, v
- 983: p
- 984: o
- 985: position
- 986: position
- 987: position
- 988: normal
- 989: uv
- 990: uv
- 991: detail
- 996: a, b, q
- 1011: i
- 1014: ia, ib, ic
- 1015: a, b, c
- 1016: pa
- 1018: n
- 1031: v
- 1032: n
- 1034: normal
- 1035: normal
- 1036: normal
- 1041: scene
- 1042: left, right, yoke, abdomen
- 1043: first, i, j
- 1048: detail
- 1053: detail
- 1060: u
- 1061: v
- 1062: start
- 1063: finish
- 1064: vertex
- 1065: uv
- 1066: detail
- 1074: u
- 1075: vertex
- 1076: uv
- 1077: uv
- 1078: detail
- 1084: scene
- 1085: ctx
- 1093: sim_phases
- 1094: sim_rest
- 1095: col
- 1100: u
- 1101: v
- 1112: cols
- 1113: grid
- 1114: saddle_cols
- 1115: vertex_normals
- 1116: id, index
- 1125: ia
- 1126: ib
- 1127: ic
- 1128: a, b, c
- 1129: pa, pb, pc, face_normal
- 1155: left, right, down, up
- 1156: p, across, vertical, normal, axis, wale
- 1157: attribute
- 1158: blend
- 1162: leg
- 1163: local
- 1164: row
- 1165: column
- 1166: left_column
- 1167: right_column
- 1168: base
- 1177: local
- 1178: row
- 1179: column
- 1180: base
- 1198: node_id
- 1201: node
- 1204: face_index
- 1208: face
- 1209: a
- 1210: b
- 1211: c
- 1212: pa
- 1213: pb
- 1214: pc
- 1215: face_normal
- 1235: blend
- 1238: rest_wale
- 1239: rest_wale
- 1240: rest_wale
- 1241: rise_weave
- 1242: rise_weave
- 1243: rise_weave
- 1250: scene
- 1251: cols, rows
- 1252: grid, leg_count
- 1253: saddle_cols, saddle_rows
- 1254: saddle_count, total
- 1255: index_capacity
- 1256: saddle_start
- 1257: saddle_end
- 1258: sections
- 1259: section_theta, section_y
- 1260: leg, j, i, cursor, row
- 1261: particles
- 1262: stock_uv
- 1263: stock_attributes
- 1264: stock_indices
- 1267: stock_vertex_count
- 1270: side
- 1271: base
- 1275: id
- 1276: u, v
- 1277: p
- 1279: stock_uv
- 1280: stock_uv
- 1285: u
- 1286: theta
- 1287: a, b
- 1290: stock_indices
- 1291: stock_indices
- 1292: stock_indices
- 1293: stock_indices
- 1294: stock_indices
- 1295: stock_indices
- 1302: theta
- 1310: f
- 1311: theta
- 1319: theta
- 1328: base
- 1332: id
- 1333: f, arch
- 1334: x
- 1335: lift
- 1336: p
- 1337: lift
- 1340: stock_uv
- 1341: stock_uv
- 1347: a, b
- 1348: stock_indices
- 1349: stock_indices
- 1350: stock_indices
- 1351: stock_indices
- 1352: stock_indices
- 1353: stock_indices
- 1356: stock_index_count

**巨集／enum 常數／typedef 結構型別**
`PROFILE_COUNT ((unsigned)`、`TORSO_COUNT ((unsigned)`、`ARCH_COUNT ((unsigned)`、`TORSO_HEIGHT`、`LOWER_ABDOMEN_Y`、`NAVEL_HEIGHT`、`TORSO_FRAME_TOP (NAVEL_HEIGHT + .170f)`、`TORSO_MESH_TOP (TORSO_FRAME_TOP + .038f)`、`PI_F`、`SQRT_HALF`、`SILK_SADDLE_ANGLE (0.75f * PI_F)`、`SILK_TIGHTS_TOP`、`SILK_SADDLE_COURSE (114.0f * TORSO_HEIGHT / 140.0f)`、`OPENING_COUNT ((unsigned)`、`ARCH_SAMPLES`、`SEAT_COUNT ((unsigned)`、`SKIRT_HULL_Y`、`SKIRT_HULL_A`、`SKIRT_MIN_Y`、`SKIRT_MAX_Y`、`SilkPointContext`、`SilkArchSample`、`SilkSaddleSection`、`SilkSkirtContext`

### `src/geometry.h`

**函數定義（原始檔行號；參數列於簽章）**
- 無
**變數宣告（原始檔行號：識別字；包含函數區域變數及結構成員）**
- 無

**巨集／enum 常數／typedef 結構型別**
`SILK_GEOMETRY_H`

### `src/jobs.c`

**函數定義（原始檔行號；參數列於簽章）**
- 33 `silk_worker_main(opaque)`
- 69 `silk_jobs_init(worker_count)`
- 106 `silk_jobs_submit(fn, argument)`
- 127 `silk_jobs_wait()`
- 138 `silk_jobs_shutdown()`
**變數宣告（原始檔行號：識別字；包含函數區域變數及結構成員）**
- 11: fn
- 12: argument
- 15: l
- 17: lock
- 18: wake
- 19: idle
- 20: workers
- 21: t
- 22: x
- 23: x
- 24: d
- 25: g
- 26: stopping
- 27: queue
- 30: g_pool
- 31: g_pool_ready
- 35: pool
- 39: job
- 52: read_index
- 71: info
- 72: i
- 90: handle
- 93: workers
- 118: fn
- 119: argument
- 120: write_index
- 140: i
- 147: stopping

**巨集／enum 常數／typedef 結構型別**
`SILK_JOB_QUEUE_CAPACITY`、`SILK_MAX_WORKERS`、`SilkJob`

### `src/jobs.h`

**函數定義（原始檔行號；參數列於簽章）**
- 無
**變數宣告（原始檔行號：識別字；包含函數區域變數及結構成員）**
- 無

**巨集／enum 常數／typedef 結構型別**
`SILK_JOBS_H`、`SilkJobPool`

### `src/main.c`

**函數定義（原始檔行號；參數列於簽章）**
- 5 `WinMain(instance, previous, command_line, show)`
**變數宣告（原始檔行號：識別字；包含函數區域變數及結構成員）**
- 3: g_app
- 7: frequency, previous_time, current_time
- 8: message
- 21: instance
- 22: drag_index
- 27: L
- 57: running
- 65: running
- 80: running
- 90: running
- 94: dt
- 95: elapsed
- 106: drag_enabled
- 107: drag_index
- 116: drag_enabled
- 117: point
- 123: drag_index
- 124: point
- 125: drag_point
- 132: running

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
- 74: c, k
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
- 180: eye
- 181: camera_distance
- 191: camera
- 192: camera
- 193: camera
- 194: camera
- 200: errors
- 201: hr
- 206: D3DCOMPILE_OPTIMIZATION_LEVEL3
- 218: message
- 219: details
- 234: label
- 235: bytes
- 236: bind_flags
- 237: usage
- 238: cpu_access
- 239: initial
- 242: desc
- 243: data
- 244: hr
- 254: ByteWidth
- 255: Usage
- 256: BindFlags
- 257: CPUAccessFlags
- 259: pSysMem
- 264: t
- 267: operation
- 270: index_count
- 282: vertices
- 292: indices
- 299: r, label, mesh, vb
- 301: operation
- 304: index_count
- 316: vertices
- 326: indices
- 334: mapped
- 335: hr
- 348: desc
- 349: data
- 350: srv
- 351: uav
- 352: operation
- 353: i
- 356: stock_vertex_count
- 369: ByteWidth
- 370: Usage
- 371: BindFlags
- 372: MiscFlags
- 373: StructureByteStride
- 374: pSysMem
- 377: Format
- 378: ViewDimension
- 379: NumElements
- 382: Format
- 383: ViewDimension
- 384: NumElements
- 394: device, particle_buffer, srv
- 399: device, particle_buffer, uav
- 402: current_particle_buffer
- 403: cloth_is_rest
- 408: label
- 409: count
- 410: stride
- 411: initial
- 412: buffer
- 415: desc
- 416: data
- 417: view
- 428: ByteWidth
- 429: Usage
- 430: BindFlags
- 431: MiscFlags
- 432: StructureByteStride
- 433: pSysMem
- 434: Format
- 435: ViewDimension
- 436: FirstElement
- 437: NumElements
- 453: stitch_node_count
- 455: stitch_nodes
- 460: stock_vertex_count
- 462: stock_stitch_ids
- 467: stitch_adjacency_count
- 469: stitch_adjacency
- 474: stitch_face_count
- 476: stitch_faces
- 481: stock_vertex_count
- 483: stock_attributes
- 490: texture_desc
- 491: sampler_desc
- 492: format_support
- 493: pixels
- 494: hr
- 523: Width
- 524: Height
- 525: ArraySize
- 526: Format
- 527: Count
- 528: Usage
- 529: BindFlags
- 533: MipLevels
- 535: MiscFlags
- 539: MipLevels
- 557: context, wool_texture, u, NULL, pixels
- 563: Filter
- 564: AddressU
- 565: AddressV
- 566: AddressW
- 567: MaxAnisotropy
- 568: ComparisonFunc
- 569: MinLOD
- 570: MaxLOD
- 577: back
- 578: depth_desc
- 579: dsv_desc
- 580: hr
- 583: height
- 597: Width
- 598: Height
- 599: MipLevels
- 600: ArraySize
- 601: Format
- 602: Count
- 603: Usage
- 604: BindFlags
- 610: Format
- 611: ViewDimension
- 618: vp
- 619: TopLeftX
- 620: TopLeftY
- 621: Width
- 622: Height
- 623: MinDepth
- 624: MaxDepth
- 632: blend
- 633: depth
- 634: raster
- 637: BlendEnable
- 638: SrcBlend
- 639: DestBlend
- 640: BlendOp
- 641: SrcBlendAlpha
- 642: DestBlendAlpha
- 643: BlendOpAlpha
- 644: RenderTargetWriteMask
- 650: DepthEnable
- 651: DepthWriteMask
- 652: DepthFunc
- 658: FillMode
- 659: CullMode
- 660: DepthClipEnable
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
- 687: window
- 688: yaw
- 689: pitch
- 690: distance
- 692: rc
- 694: width
- 695: height
- 697: width
- 699: height
- 703: Width
- 704: Height
- 705: Format
- 706: Count
- 707: BufferUsage
- 708: BufferCount
- 709: OutputWindow
- 710: Windowed
- 711: SwapEffect
- 741: driver_command_lists
- 742: driver_concurrent_creates
- 753: device, NULL
- 757: device, NULL
- 763: SemanticName
- 764: Format
- 765: InputSlotClass
- 766: SemanticName
- 767: Format
- 768: AlignedByteOffset
- 769: InputSlotClass
- 770: SemanticName
- 771: Format
- 772: AlignedByteOffset
- 773: InputSlotClass
- 774: SemanticName
- 775: SemanticIndex
- 776: Format
- 777: AlignedByteOffset
- 778: InputSlotClass
- 799: device, NULL
- 803: device, NULL
- 809: SemanticName
- 810: Format
- 811: InputSlotClass
- 832: device, NULL
- 836: device, NULL
- 839: SemanticName
- 840: Format
- 841: InputSlotClass
- 842: SemanticName
- 843: Format
- 844: AlignedByteOffset
- 845: InputSlotClass
- 846: SemanticName
- 847: Format
- 848: AlignedByteOffset
- 849: InputSlotClass
- 872: device, NULL
- 876: device, NULL
- 898: device, NULL
- 915: ByteWidth
- 916: Usage
- 917: BindFlags
- 927: ByteWidth
- 944: body_index_count
- 945: skirt_index_count
- 946: hem_index_count
- 947: waistband_index_count
- 956: stock_uv
- 965: stock_indices
- 977: stock_index_count
- 989: initialized
- 991: diagnostic
- 995: driver_command_lists
- 996: driver_concurrent_creates
- 1023: message
- 1046: hr
- 1049: fatal_error
- 1052: width
- 1053: height
- 1057: fatal_error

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
- 139: scene
- 140: dt
- 141: elapsed
- 142: drag_index
- 143: drag_origin
- 144: drag_point
- 147: renderer, scene, mouse_x, mouse_y
- 150: renderer, scene, mouse_x, mouse_y

**巨集／enum 常數／typedef 結構型別**
`SILK_RENDERER_H`、`COBJMACROS`、`WIN32_LEAN_AND_MEAN`、`SilkCameraCB`、`SilkClothCB`、`SilkRenderer`

### `src/renderer_draw.c`

**函數定義（原始檔行號；參數列於簽章）**
- 8 `silk_dispatch_cloth(r, scene, dt, elapsed, drag_index, drag_origin, drag_point, drag_enabled)`
- 98 `silk_draw_textile(r, vb, ib, index_count, vertex_shader, pixel_shader, tint, transparent)`
- 135 `silk_draw_skirt(r, tint)`
- 141 `silk_draw_hem(r, tint)`
- 146 `silk_draw_waistband(r, tint)`
- 153 `silk_draw_solid(r, vb, ib, index_count, tint)`
- 179 `silk_renderer_draw(r, scene, dt, elapsed, drag_index, drag_origin, drag_point, drag_enabled)`
**變數宣告（原始檔行號：識別字；包含函數區域變數及結構成員）**
- 9: scene
- 10: dt
- 11: elapsed
- 12: drag_index
- 13: drag_origin
- 14: drag_point
- 17: cb
- 18: src
- 19: dst
- 20: cbuffer
- 21: null_uav
- 22: p
- 25: dt
- 26: time
- 27: wind_strength
- 28: drag_strength
- 29: particle_count
- 30: grid_u
- 31: grid_v
- 32: grid_stride
- 33: drag_enabled
- 34: drag_index
- 35: drag_x
- 36: drag_y
- 37: drag_z
- 38: stiffness
- 39: stitch_patch_enabled
- 43: context, stitch_node_buffer, u, NULL, stitch_nodes
- 44: stitch_weights_dirty
- 48: local
- 49: row
- 50: column
- 51: drag_origin_x
- 52: drag_origin_y
- 53: drag_origin_z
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
- 66: drag_u
- 67: drag_v
- 68: drag_radius
- 77: initial_count
- 78: srvs
- 79: null_srvs
- 93: current_particle_buffer
- 99: vb
- 100: ib
- 101: index_count
- 102: vertex_shader
- 103: pixel_shader
- 104: tint
- 107: stride, offset
- 108: cb
- 109: wool
- 110: null_srv
- 111: sampler
- 112: null_sampler
- 149: waistband_vb, waistband_ib, waistband_index_count, skirt_vs, waistband_ps, tint
- 152: d
- 155: stride, offset
- 156: cb
- 157: skin_srvs
- 158: null_srvs
- 159: sampler
- 160: null_sampler
- 180: scene
- 181: dt
- 182: elapsed
- 183: drag_index
- 184: drag_origin
- 185: drag_point
- 188: body_tint
- 189: skirt_tint
- 190: hosiery_tint
- 191: clear
- 192: cb
- 193: stride, offset
- 194: present_result
- 195: fixed_dt
- 196: particles
- 210: cloth_is_rest
- 215: cloth_accumulator
- 216: cloth_is_rest
- 249: stock_srvs
- 250: stitch_particle_node_srv, stitch_node_srv, stitch_face_srv
- 257: null_srvs
- 263: message
- 271: removed_reason
- 281: fatal_error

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
- 34 `silk_ray_triangle(origin, direction, a, b, c, distance, bary_u, bary_v)`
- 66 `silk_renderer_pick_surface(r, scene, mouse_x, mouse_y, hit)`
- 272 `silk_renderer_pick_particle(r, scene, mouse_x, mouse_y, particle_index)`
- 283 `silk_renderer_skirt_drag_delta(r, dx, dy)`
- 310 `silk_renderer_drag_target(r, origin, dx, dy)`
**變數宣告（原始檔行號：識別字；包含函數區域變數及結構成員）**
- 12: r
- 17: r
- 22: aspect
- 23: height
- 35: direction
- 36: a
- 37: b
- 38: c
- 39: distance
- 40: bary_u
- 43: edge1, edge2
- 44: pvec, tvec, qvec
- 45: determinant, inverse, u, v, t
- 67: r, scene, mouse_x, mouse_y
- 69: cp, sp, sy, cy, aspect, ortho_height, ndc_x, ndc_y
- 70: origin, forward, right, up, direction, hit_point
- 71: best
- 72: i
- 76: surface
- 88: SILK_CAMERA_BASE_DISTANCE
- 94: horizontal
- 95: vertical
- 105: ia, ib, ic
- 106: a, b, c
- 107: distance, u, v
- 111: position
- 114: position
- 117: position
- 122: surface
- 123: triangle
- 124: triangle
- 125: triangle
- 126: barycentric
- 127: barycentric
- 128: barycentric
- 130: distance
- 137: ha, hb
- 139: a, b, c
- 140: distance, u, v, w, uvx, uvy
- 141: across, down, fx, fy
- 142: col, row, stride, oa, ob
- 147: position
- 150: position
- 153: position
- 159: v
- 161: v
- 172: triangle
- 173: triangle
- 174: triangle
- 175: barycentric
- 176: barycentric
- 177: barycentric
- 181: triangle
- 182: triangle
- 183: triangle
- 184: barycentric
- 185: barycentric
- 186: barycentric
- 188: surface
- 192: outer
- 193: weight
- 202: ia, ib, ic
- 203: a, b, c
- 204: distance, u, v
- 208: position
- 211: position
- 214: position
- 219: surface
- 220: triangle
- 221: triangle
- 222: triangle
- 223: barycentric
- 224: barycentric
- 225: barycentric
- 227: distance
- 235: ia, ib, ic
- 236: pa, pb, pc
- 237: a, b, c
- 238: distance, u, v, w
- 250: surface
- 251: triangle
- 252: triangle
- 253: triangle
- 255: barycentric
- 256: barycentric
- 257: barycentric
- 258: particle_index
- 260: distance
- 267: distance
- 268: point
- 273: r, scene, mouse_x, mouse_y
- 275: hit
- 285: result, forward, right, up
- 286: cp, sp, sy, cy, scale, move_x, move_y, distance, depth, clamp_scale
- 304: x
- 305: y
- 306: z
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
- 19 `silk_resource_hresult_ok(operation, hr)`
- 31 `silk_resource_log_invalid(operation)`
- 84 `silk_wic_set_failure(error, error_capacity, name, step, hr)`
- 103 `silk_wic_check(error, error_capacity, name, step, hr)`
- 112 `silk_create_wic_texture(r, factory, name, filename, texture, srv, error, error_capacity)`
- 293 `silk_load_skin_textures(r, error, error_capacity)`
- 358 `silk_release_skin_textures(r)`
**變數宣告（原始檔行號：識別字；包含函數區域變數及結構成員）**
- 23: message
- 33: message
- 113: factory
- 114: name
- 115: filename
- 116: texture
- 117: srv
- 118: error
- 121: decoder
- 122: frame
- 123: converter
- 124: pixels, row_buffer
- 125: row_bytes
- 126: width, height, support, row
- 127: pixel_bytes
- 128: desc
- 129: initial
- 130: hr
- 131: success
- 132: generate_mips
- 147: filename, NULL, GENERIC_READ, WICDecodeMetadataCacheOnLoad
- 200: top
- 201: bottom
- 222: Width
- 223: Height
- 224: ArraySize
- 225: Format
- 226: Count
- 227: Usage
- 228: BindFlags
- 229: MipLevels
- 232: MipLevels
- 234: MiscFlags
- 240: pSysMem
- 241: SysMemPitch
- 252: context, texture, u, NULL, pixels, row_bytes
- 261: diagnostic
- 280: diagnostic
- 295: factory
- 296: hr
- 297: result
- 298: com_initialized

**巨集／enum 常數／typedef 結構型別**
`SAFE_RELEASE(p)`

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
- 13: vertex_count
- 19: stock_indices
- 30: index_count
- 36: indices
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
- 106 `skirt_clamp(x, a, b)`
- 111 `skirt_smooth(a, b, x)`
- 117 `skirt_add(a, b)`
- 123 `skirt_sub(a, b)`
- 129 `skirt_scale(a, s)`
- 135 `skirt_dot(a, b)`
- 140 `skirt_length(a)`
- 145 `skirt_cross(a, b)`
- 151 `skirt_normalize(v)`
- 164 `skirt_fold_slope(i, column)`
- 185 `skirt_fold_sample(x, column)`
- 204 `skirt_fold_depth(phase)`
- 209 `skirt_pleating(v)`
- 214 `skirt_node(column, row)`
- 219 `skirt_read_vertex(v)`
- 225 `skirt_write_vertex(v, p)`
- 232 `skirt_hull_sample(sim, x, y, z)`
- 253 `skirt_clear_contact(sim)`
- 258 `skirt_deposit(sim, x, y, z)`
- 293 `skirt_collide(sim, p, pad)`
- 309 `skirt_add_link(sim, a, b, stiffness)`
- 323 `skirt_compute_normals(mesh)`
- 375 `skirt_unwrap(value, near_value)`
- 380 `skirt_separate_panels(sim, mesh)`
- 450 `skirt_create_hem_mesh(sim, mesh)`
- 501 `skirt_update_hem_mesh(sim, outer, inner)`
- 557 `skirt_create_waistband(mesh)`
- 592 `skirt_waistband_top(nx, nz)`
- 598 `skirt_waist_support(sim, y, nx, nz)`
- 605 `skirt_fitted_waist_radius(sim, y, nx, nz)`
- 612 `skirt_update_waistband(sim, outer, band)`
- 656 `skirt_flush_range(opaque)`
- 675 `skirt_flush(sim, scene)`
- 707 `skirt_update_air(sim, time, strength)`
- 747 `skirt_step_fixed(sim, dt, wind_time, wind_strength, stocking_active, stocking_held, stocking_origin, stocking_target)`
- 886 `skirt_allocate(sim)`
- 917 `skirt_create_links(sim)`
- 940 `skirt_create_render_map(sim, mesh)`
- 972 `silk_skirt_init(scene, hull_radii, rest_positions)`
- 1056 `silk_skirt_destroy(scene)`
- 1097 `silk_skirt_begin_drag(scene, triangle, barycentric)`
- 1161 `silk_skirt_move_drag(scene, delta)`
- 1171 `silk_skirt_release_drag(scene)`
- 1181 `silk_skirt_update(scene, dt, wind_time, wind_strength, stocking_active, stocking_held, stocking_origin, stocking_target)`
- 1221 `silk_skirt_take_dirty(scene)`
**變數宣告（原始檔行號：識別字）**
- 30: a
- 31: b
- 32: rest_length
- 33: stiffness
- 38: index
- 39: origin
- 40: weight
- 43: m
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
- 82: skirt_phases
- 84: skirt_folds
- 95: hem_initial
- 113: t
- 119: r
- 125: r
- 131: r
- 147: r
- 153: length
- 158: x
- 159: y
- 160: z
- 167: h0, h1, left, right, a, b, w0, w1
- 188: h, t, q, m0, m1
- 221: p
- 227: position
- 228: position
- 229: position
- 234: fy
- 237: az
- 238: fa
- 243: u, v
- 244: r00
- 245: r10
- 246: r01
- 247: r11
- 248: lo
- 249: hi
- 260: radial, az, r
- 261: ix, jy, j, i
- 262: m
- 286: hull_contact
- 288: hull_contact
- 295: x
- 296: z
- 297: y
- 298: radial
- 299: padding
- 300: support
- 303: scale
- 304: x
- 305: z
- 311: link
- 312: d
- 316: a
- 317: b
- 319: rest_length
- 320: stiffness
- 325: i
- 328: normal
- 329: normal
- 330: normal
- 334: ia, ib, ic
- 335: a
- 336: b
- 337: c
- 338: n
- 351: n
- 353: normal
- 354: normal
- 355: normal
- 359: rows
- 362: a
- 363: b
- 364: n0
- 365: n1
- 366: n
- 368: normal
- 369: normal
- 370: normal
- 382: col, pass
- 383: hem_segments
- 384: row_width
- 385: v
- 388: p
- 389: angle
- 391: waist_angles
- 395: p
- 396: angle
- 398: hem_angles
- 404: next
- 405: turn
- 406: space
- 407: overlap
- 416: end
- 419: lo
- 420: hi
- 421: hem_angles
- 423: hem_angles
- 427: seam
- 428: top
- 429: seam_y
- 430: ceiling
- 433: k
- 436: id
- 437: y
- 438: w
- 439: angle
- 440: radius
- 441: p
- 452: j, i, cursor
- 453: initial_count
- 454: appended_count
- 455: hem_rows
- 456: hem_turn
- 457: vertex_count
- 458: index_count
- 459: vertices
- 460: indices
- 467: v
- 468: hem_turn
- 469: hem_turn
- 472: hem_turn
- 473: hem_turn
- 474: hem_turn
- 479: id
- 480: uv
- 481: uv
- 488: a
- 489: b
- 490: indices
- 491: indices
- 492: indices
- 493: indices
- 494: indices
- 495: indices
- 503: j, i
- 504: shell
- 507: v
- 508: inset
- 509: drop
- 510: row
- 511: lo
- 512: f
- 515: a
- 516: b
- 517: pa
- 518: pb
- 519: p
- 520: na
- 521: nb
- 522: n
- 523: rz, radial, turn, len, down
- 539: q
- 551: sim
- 552: vertices
- 553: begin
- 554: end
- 559: i, j, cursor
- 560: vertex_count
- 561: index_count
- 562: vertices
- 563: indices
- 570: v
- 571: uv
- 572: uv
- 579: a
- 580: b
- 581: indices
- 582: indices
- 583: indices
- 584: indices
- 585: indices
- 586: indices
- 594: front
- 600: skin
- 601: layers
- 607: radius
- 608: chord
- 614: i, j
- 617: source
- 618: p
- 623: t
- 624: v
- 625: turn
- 626: inside
- 629: source
- 630: p, q
- 631: z
- 632: radius
- 633: nx, nz, y, cut, below, continued, support, along, ease, thickness, fitted, result
- 658: job
- 659: sim
- 660: a
- 663: q
- 664: p
- 667: id
- 668: w
- 677: m
- 681: jobs
- 682: vertices
- 683: i, submitted
- 688: sim
- 689: vertices
- 690: begin
- 691: end
- 703: dirty
- 704: gpu_dirty
- 709: phase
- 710: cycle
- 711: i
- 712: peak
- 719: heading
- 720: last_gust
- 722: wind_x
- 723: wind_z
- 726: x
- 727: z
- 728: along
- 729: radius
- 730: flow_delay
- 731: exposure
- 736: t
- 737: envelope
- 738: variation
- 740: speed
- 741: air_speed
- 748: dt
- 749: wind_time
- 750: wind_strength
- 751: stocking_active
- 752: stocking_held
- 753: stocking_origin
- 756: windy
- 757: forced
- 758: a, iteration, q
- 759: damping
- 761: awake
- 763: awake
- 771: h, memory, fx, fy, fz
- 772: speed
- 773: p, previous, velocity, acceleration
- 774: row, col, left, right, up, down
- 790: tx
- 791: sy
- 792: normal
- 793: relative
- 794: normal_speed, pressure, drag, inverse_density, lift, rx, rz, outward
- 796: x
- 797: y
- 798: z
- 813: dx
- 814: dz
- 815: reach
- 816: influence
- 825: k
- 831: position
- 832: previous
- 836: reverse
- 839: e
- 840: link
- 841: a0, b0
- 842: wa, wb, w
- 843: delta
- 844: len, correction
- 852: position
- 853: position
- 859: pin
- 860: id
- 861: w
- 862: target
- 863: position
- 872: remaining
- 873: previous
- 874: mix
- 877: position
- 879: previous
- 883: dirty
- 888: hull_count
- 889: render_count
- 890: rest
- 891: position
- 892: previous
- 893: calm_pose
- 894: mobility
- 895: hem
- 896: clearance
- 897: air_response
- 898: air_speed
- 899: flow_delay
- 900: exposure
- 901: links
- 902: render_ids
- 903: render_weights
- 904: render_clearance
- 905: render_rest
- 906: hull_radii
- 907: hull_contact
- 908: pins
- 909: hem_angles
- 910: waist_angles
- 914: waist_angles
- 919: j, i
- 924: a
- 942: id
- 945: vertex
- 946: across
- 947: sector
- 948: phase
- 949: k
- 950: fx, fy, t
- 951: j, col
- 959: render_ids
- 960: render_ids
- 961: render_ids
- 962: render_ids
- 963: render_weights
- 964: render_weights
- 965: render_weights
- 966: render_weights
- 967: render_clearance
- 968: render_rest
- 974: sim
- 975: j, i, a
- 976: total_area
- 983: skirt_sim
- 987: hull_count
- 994: id
- 995: v
- 996: p
- 997: rest
- 998: position
- 999: previous
- 1000: mobility
- 1001: hem
- 1002: clearance
- 1007: row
- 1008: col
- 1009: left
- 1010: right
- 1011: up
- 1012: down
- 1013: tx
- 1014: sy
- 1015: air_response
- 1019: mean_area
- 1022: row, col
- 1023: left
- 1024: right
- 1025: up
- 1026: down
- 1027: tx
- 1028: sy
- 1029: area
- 1035: wind_x
- 1036: wind_z
- 1037: last_gust
- 1038: awake
- 1043: SKIRT_FIXED_DT, f
- 1044: calm_pose
- 1048: awake
- 1049: dirty
- 1051: gpu_dirty
- 1052: initialized
- 1058: sim
- 1088: skirt_sim
- 1099: sim
- 1100: attachment
- 1101: anchor
- 1102: total, best
- 1103: nearest, a, k, q
- 1112: vertex
- 1117: id
- 1133: d2
- 1141: pin
- 1142: index
- 1143: origin
- 1144: weight
- 1149: pin
- 1150: index
- 1151: origin
- 1152: weight
- 1154: pinch
- 1155: grab_delta
- 1156: awake
- 1157: dirty
- 1163: sim
- 1166: grab_delta
- 1167: awake
- 1168: dirty
- 1173: sim
- 1176: pinch
- 1177: pin_count
- 1178: awake
- 1182: dt
- 1183: wind_time
- 1184: wind_strength
- 1185: stocking_active
- 1186: stocking_held
- 1187: stocking_origin
- 1190: sim
- 1197: t
- 1203: p
- 1223: sim
- 1224: dirty
- 1228: gpu_dirty

**巨集／enum 常數／結構或 cbuffer 型別**
`SKIRT_SECTORS`、`SKIRT_PHASES`、`SKIRT_SIM_U (SKIRT_SECTORS * SKIRT_PHASES)`、`SKIRT_SIM_V`、`SKIRT_SIM_COUNT (SKIRT_SIM_U * (SKIRT_SIM_V + 1u)`、`SKIRT_RENDER_U`、`SKIRT_RENDER_V`、`SKIRT_RENDER_STRIDE (SKIRT_RENDER_U + 1u)`、`SKIRT_HULL_Y`、`SKIRT_HULL_A`、`SKIRT_HULL_STRIDE (SKIRT_HULL_A + 1u)`、`SKIRT_HULL_MIN_Y`、`SKIRT_HULL_MAX_Y`、`SKIRT_CENTER_Z (-.048f)`、`SKIRT_TAU`、`SKIRT_FIXED_DT (1.0f / 90.0f)`、`SKIRT_WAIST_ROWS`、`SKIRT_WAIST_STRIDE`、`SilkSkirtLink`、`SilkSkirtPin`、`SilkSkirtSim`、`SilkSkirtFlushJob`、`(anonymous)`

### `src/skirt.h`

**函數定義（原始檔行號）**
- 無
**變數宣告（原始檔行號：識別字）**
- 7: dt
- 8: wind_time
- 9: wind_strength
- 10: stocking_active
- 11: stocking_held
- 12: stocking_origin

**巨集／enum 常數／結構或 cbuffer 型別**
`SILK_SKIRT_H`

### `src/stitch.c`

**函數定義（原始檔行號）**
- 31 `silk_stitch_hash(x, y, z)`
- 40 `silk_stitch_edge_compare(left, right)`
- 50 `silk_stitch_face_compare(left, right)`
- 64 `silk_stitch_vertex(scene, table, mask, particle, node_count)`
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
- 65: scene, table, mask, particle
- 67: p
- 68: x
- 69: y
- 70: z
- 71: slot
- 82: id
- 83: stock_stitch_ids
- 92: x
- 93: y
- 94: z
- 95: node
- 96: stock_stitch_ids
- 97: representative
- 98: copy_count
- 105: vertex_count
- 106: index_count
- 107: hash_capacity, mask, node_count, edge_count, unique_edges
- 108: face_ref_count, i, cursor
- 109: table
- 110: edges
- 111: face_refs
- 112: degree, write
- 124: stock_stitch_ids
- 125: stitch_nodes
- 133: node
- 135: stock_stitch_ids
- 139: a
- 140: b
- 141: c
- 142: na, nb, nc
- 143: pair
- 156: k
- 158: x, y
- 163: temp
- 182: stitch_adjacency_count
- 183: stitch_adjacency
- 190: adjacent_offset
- 191: adjacent_count
- 205: a
- 206: b
- 207: c
- 208: ids
- 209: SILK_STITCH_INVALID
- 213: k
- 215: id
- 218: node
- 219: face
- 230: b
- 237: face_offset
- 240: stitch_face_count
- 243: stitch_faces
- 252: b
- 256: stitch_node_count
- 279: stock_stitch_ids
- 280: stitch_nodes
- 281: stitch_adjacency
- 282: stitch_faces
- 283: stitch_node_count
- 284: stitch_adjacency_count
- 285: stitch_face_count
- 286: stitch_shared_node_count
- 299: i
- 305: weight
- 306: load_weight
- 308: stitch_patch_active
- 309: stitch_weights_dirty
- 314: seen
- 315: queue
- 316: head, tail, anchor
- 317: result
- 320: stitch_node_count
- 334: id
- 335: node
- 336: sample
- 337: dx
- 338: dy
- 339: dz
- 340: distance
- 341: k
- 347: remain
- 348: weight
- 349: load_weight
- 353: other
- 361: stitch_patch_active
- 362: stitch_weights_dirty
- 379: stock_stitch_ids
- 380: stitch_nodes
- 381: stitch_adjacency
- 382: stitch_faces
- 383: stitch_node_count
- 384: stitch_adjacency_count
- 385: stitch_face_count
- 386: stitch_shared_node_count
- 387: stitch_patch_active
- 388: stitch_weights_dirty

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
- 6 `silk_clampf(value, lo, hi)`
- 11 `silk_window_proc(window, message, wparam, lparam)`
- 138 `silk_create_window(app)`
- 172 `silk_set_executable_directory()`
**變數宣告（原始檔行號：識別字）**
- 13: app
- 17: create
- 33: x
- 34: y
- 37: drag_enabled
- 38: drag_index
- 39: skirt_drag
- 40: drag_delta
- 41: drag_settle_time
- 42: camera_drag
- 43: drag_origin_x
- 44: drag_origin_y
- 49: drag_index
- 50: drag_enabled
- 52: drag_point
- 56: skirt_drag
- 62: camera_drag
- 63: drag_yaw
- 64: drag_pitch
- 71: x
- 72: y
- 76: drag_point
- 78: x
- 79: y
- 80: z
- 84: drag_delta
- 90: yaw
- 91: pitch
- 101: drag_enabled
- 102: drag_settle_time
- 106: drag_enabled
- 107: drag_index
- 111: skirt_drag
- 112: camera_drag
- 120: distance
- 140: wc
- 141: rect
- 142: style
- 143: class_name
- 146: cbSize
- 147: style
- 148: lpfnWndProc
- 149: hInstance
- 150: hCursor
- 151: hbrBackground
- 152: lpszClassName
- 157: window
- 163: left
- 164: top
- 167: instance
- 174: path
- 175: length
- 176: attributes
- 177: i

**巨集／enum 常數／結構或 cbuffer 型別**
無

### `src/wool.c`

**函數定義（原始檔行號）**
- 21 `silk_wool_random(random)`
- 27 `silk_wool_channel(value)`
- 36 `silk_wool_blend(pixels, x, y, coverage, color)`
- 51 `silk_wool_stroke_copy(pixels, points, radius, offset_x, offset_y, color)`
- 120 `silk_wool_draw_fibre(pixels, x, y, dx, dy, bend, width, color)`
**變數宣告（原始檔行號：識別字）**
- 12: x
- 13: y
- 18: state
- 23: state
- 38: pixel
- 39: c
- 52: points
- 53: radius
- 54: offset_x
- 55: offset_y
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
- 121: pixels, x, y, dx, dy, bend, width
- 123: points
- 124: offsets_x, offsets_y
- 125: count_x, count_y
- 126: margin
- 127: control_x
- 128: control_y
- 129: i
- 133: t
- 134: inverse
- 135: x
- 136: y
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
- 188: swirl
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
- 5: texture
- 6: srv
- 7: expected_width
- 10: desc
- 25: Width
- 26: Height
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
- 5 `fail(message)`
- 11 `main()`
**變數宣告（原始檔行號：識別字）**
- 13: scene
- 14: contact
- 15: indices
- 16: particles
- 17: shared
- 19: rest
- 20: rest
- 21: rest
- 22: rest
- 23: rest
- 24: rest
- 25: rest
- 26: rest
- 27: rest
- 29: rest
- 30: rest
- 31: rest
- 32: rest
- 33: rest
- 34: rest
- 36: particles
- 37: stock_indices
- 38: stock_vertex_count
- 39: stock_index_count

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
- 16 `validate_skirt_input_layout(test, bytecode)`
- 71 `compile_one(test)`
- 119 `shader_directory_from_executable(directory)`
- 143 `main()`
**變數宣告（原始檔行號：識別字）**
- 11: file
- 12: entry
- 13: target
- 18: semantics
- 19: formats
- 20: DXGI_FORMAT_R32G32B32_FLOAT
- 21: offsets
- 22: elements
- 23: feature_level
- 24: device
- 25: context
- 26: layout
- 27: hr
- 28: i
- 33: SemanticName
- 34: Format
- 35: AlignedByteOffset
- 36: InputSlotClass
- 40: D3D_DRIVER_TYPE_WARP, NULL, u, D3D11_SDK_VERSION, device, feature_level
- 73: code
- 74: errors
- 75: hr
- 78: entry
- 79: target
- 80: D3DCOMPILE_OPTIMIZATION_LEVEL3
- 88: file
- 89: entry
- 90: target
- 101: file
- 102: entry
- 103: target
- 121: executable
- 122: candidate
- 123: separator
- 124: length
- 125: resolved
- 145: tests
- 156: directory
- 157: path
- 158: test
- 159: i
- 181: file

**巨集／enum 常數／結構或 cbuffer 型別**
`COBJMACROS`、`ShaderCase`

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

- `src/app.h`：`silk_create_window`、`silk_set_executable_directory`
- `src/geometry.h`：`silk_scene_build`、`silk_scene_destroy`、`silk_waist_radius`
- `src/jobs.h`：`silk_jobs_init`、`silk_jobs_submit`、`silk_jobs_wait`、`silk_jobs_shutdown`
- `src/renderer.h`：`silk_renderer_init`、`silk_renderer_destroy`、`silk_renderer_resize`、`silk_renderer_draw`、`silk_renderer_pick_surface`、`silk_renderer_skirt_drag_delta`、`silk_renderer_pick_particle`、`silk_renderer_drag_target`
- `src/renderer_internal.h`：`silk_update_camera`、`silk_upload_dynamic_mesh`
- `src/resources.h`：`silk_load_skin_textures`、`silk_release_skin_textures`
- `src/scene_internal.h`：`silk_prepare_arch_offsets`、`silk_build_body`、`silk_build_stockings`、`silk_build_skirt`、`silk_build_stock_attributes`
- `src/skirt.h`：`silk_skirt_init`、`silk_skirt_destroy`、`silk_skirt_update`、`silk_skirt_begin_drag`、`silk_skirt_move_drag`、`silk_skirt_release_drag`、`silk_skirt_take_dirty`
- `src/stitch.h`：`silk_stitch_build`、`silk_stitch_begin_patch`、`silk_stitch_end_patch`、`silk_stitch_destroy`

## Python

### `scripts/format_html.py`

**函數定義（原始檔行號）**
- 26 `run_formatter(command, source)`
- 44 `prettier_command()`
- 55 `format_html(source)`
- 58 `hide(pattern, value)`
- 59 `replace(match)`
- 102 `format_css(source)`
- 103 `replace(match)`
- 122 `format_glsl_literals(source)`
- 143 `format_scripts(source)`
- 146 `replace(match)`
- 195 `validate_scripts(source)`
- 215 `main()`

**變數／參數以外的賦值目標（原始檔行號）**
- 14: ROOT
- 15: HTML_PATH
- 16: STYLE_RE
- 17: SCRIPT_RE
- 18: GLSL_SIGNAL
- 28: command
- 29: result
- 31: cwd
- 32: input
- 33: text
- 34: encoding
- 35: stdout
- 36: stderr
- 37: check
- 45: script
- 47: node
- 49: executable
- 56: preserved
- 66: marker
- 74: source
- 75: source
- 76: formatted
- 94: marker, body
- 97: formatted
- 104: body
- 125: template
- 126: matches
- 127: match
- 128: shader
- 131: formatted
- 139: source
- 144: index
- 149: body
- 157: body
- 169: body
- 180: body
- 185: original
- 186: leading_newline
- 187: trailing_newline
- 188: body
- 189: body
- 196: temp_dir
- 197: index, match
- 198: body
- 201: path
- 203: result
- 205: cwd
- 206: text
- 207: stdout
- 208: stderr
- 209: check
- 216: check_only
- 217: original_bytes
- 218: original
- 219: normalized
- 221: formatted
- 222: formatted
- 223: formatted
- 228: offset
- 229: start
- 230: end

**匯入**
- `__future__ → annotations`
- `os`
- `re`
- `shutil`
- `subprocess`
- `sys`
- `tempfile`
- `pathlib → Path`

> 關鍵字參數（例如 `subprocess.run` 的 `cwd=`、`stdout=`、`check=`）不列為變數；函數參數已列於函數簽章。


## Shell

### `scripts/build.sh`

**函數定義**
- 無（Shell 使用條件分支與命令流程，未定義 shell function）

**變數（原始檔行號）**
- 14: target
- 21: mode
- 24: mode

**其他輸入**
- `MSYSTEM`：環境變數，用來確認 UCRT64 執行環境。
- `$1`：可選 build mode；`$#`：參數數量。
- `gcc -dumpmachine`：輸出寫入 `target`，確認 MinGW-w64 triple。

## Makefile

### `Makefile`

**Make 變數（原始檔行號）**
- 1: CC
- 2: TARGET
- 3: BUILD_DIR
- 4: DIST_DIR
- 5: SOURCES
- 6: OBJECTS
- 7: DEPFILES
- 8: HEADERS
- 9: SHADERS
- 10: TEXTURES
- 11: CPPFLAGS
- 12: CFLAGS
- 13: LDFLAGS
- 14: LDLIBS

**規則／目標（原始檔行號；非函數）**
- 15: .PHONY
- 17: all
- 22: stage-shaders
- 26: stage-textures
- 35: check-shaders
- 41: check-stitch
- 47: check-wool
- 53: check-resources
- 56: verify
- 62: package
- 68: clean

## YAML

### `.github/workflows/windows-ucrt.yml`

**工作流程欄位與設定（原始檔行號）**
- 1: name = Windows UCRT64 Make build
- 3: on
- 4: push
- 5: branches = [main, native-d3d11-foundation]
- 6: pull_request
- 7: branches = [main]
- 9: permissions
- 10: contents = write
- 12: jobs
- 13: build
- 14: runs-on = windows-latest
- 15: defaults
- 16: run
- 17: shell = msys2 {0}
- 18: steps
- 21: with
- 22: python-version = "3.12"
- 24: with
- 25: node-version = "22"
- 27: with
- 28: msystem = UCRT64
- 29: update = true
- 30: install = >-
- 34: if = github.event_name == 'push' && github.ref == 'refs/heads/native-d3d11-foundation'
- 35: shell = pwsh
- 36: run = |
- 42: if = github.event_name == 'push' && github.ref == 'refs/heads/native-d3d11-foundation'
- 43: shell = pwsh
- 44: run = |
- 73: run = bash scripts/build.sh release
- 75: uses = actions/upload-artifact@v4
- 76: with
- 77: name = silk-native-windows-ucrt64
- 78: path = dist/
- 80: if = github.event_name == 'push' && github.ref == 'refs/heads/native-d3d11-foundation'
- 81: shell = pwsh
- 82: run = |

**GitHub Actions expression**
- 無

> YAML 本身沒有一般函數定義；`jobs`、`steps`、`env`、`with` 等是工作流程結構／設定欄位，不應誤當成程式函數。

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
