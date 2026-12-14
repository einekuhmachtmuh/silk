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
>
### `src/app.h`

**函數定義（行號）**
- 無

**變數宣告（行號：識別字）**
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

**巨集／enum 常數**
`SILK_APP_H`

### `src/geometry.c`

**函數定義（行號）**
- 50 `PROFILE_COUNT(x, a, b)`
- 65 `smooth_s(a, b, x)`
- 70 `gauss_s(x, c, w)`
- 75 `v3(x, y, z)`
- 80 `sub3(a, b)`
- 84 `cross3(a, b)`
- 88 `normalize3(v)`
- 100 `normalize3_zero(v)`
- 113 `curve_sample(rows, count, x, column)`
- 167 `sample_profile(y, c)`
- 171 `half_depth(y)`
- 175 `torso_section(y, width, front, back)`
- 181 `pelvic_surface(y, sn, cs)`
- 207 `half_pelvis(y, side, sn, cs)`
- 220 `stance_height(y, side)`
- 224 `adductor_width(y, medial, c)`
- 230 `leg_center(y, side, x, z)`
- 238 `thigh_surface(u, v, side)`
- 323 `OPENING_COUNT(u, side)`
- 329 `silk_cut_height(theta)`
- 334 `silk_saddle_floor(f)`
- 347 `silk_arch_compare(a, b)`
- 363 `SEAT_COUNT(ax)`
- 368 `silk_prepare_arch_offsets()`
- 431 `silk_leg_point(u, v, side, gap)`
- 510 `silk_course_offset(theta)`
- 516 `silk_course_height(h, offset)`
- 520 `silk_rise_height(h)`
- 524 `silk_brief_waist(theta)`
- 531 `silk_inguinal_recess(x, y)`
- 538 `silk_saddle_rail(theta, side, y)`
- 550 `silk_tights_form(theta, side, y)`
- 554 `silk_saddle_normal(theta, y, ny, nz)`
- 586 `silk_tights_support(theta, side, y)`
- 622 `silk_tights_point(u, v, side)`
- 636 `silk_saddle_section(theta, y)`
- 660 `silk_set_particle(p, v)`
- 668 `silk_abdomen_azimuth(u)`
- 674 `silk_abdomen_point(u, v)`
- 711 `silk_body_point(opaque, u, v)`
- 734 `silk_waist_fit(y)`
- 738 `silk_skirt_sample(field, x, y, z)`
- 752 `silk_build_skirt_hull(ctx)`
- 890 `silk_waist_radius(y, nx, nz)`
- 901 `silk_waist_support(ctx, y, nx, nz)`
- 908 `silk_fitted_waist_radius(ctx, y, nx, nz)`
- 914 `silk_fold_pleat(phase, column)`
- 928 `silk_skirt_point(opaque, u, v)`
- 961 `silk_mesh_append(mesh, uc, vc, point, context)`
- 1007 `silk_mesh_compute_normals(mesh)`
- 1037 `silk_build_body(arg)`
- 1080 `silk_build_skirt(arg)`
- 1108 `silk_build_stock_attributes(scene)`
- 1246 `silk_build_stockings(arg)`

**變數宣告（行號：識別字）**
- 12: kind
- 13: side
- 16: profile
- 24: torso_sections
- 38: thigh_arch
- 67: t
- 72: q
- 77: p
- 90: q
- 102: q
- 116: slope0, slope1, h, t, q, da, db, w0, w1, h0, h1, left, right
- 183: width, frontZ, backZ, x, ax, mid, depth, front, back, shaped, height, seat, cheek, groove, sacrum, backArc
- 184: iliac
- 205: y
- 209: theta
- 212: phi
- 216: z, anterior
- 226: gap
- 227: q
- 232: bend, support
- 240: y, a, s, c, medial
- 241: rx, rz, cx, cz, anterior, posterior
- 242: joint, height, halfFace, capRadius, facet, recess, quad, tibialRidge, thighPlane
- 243: calfHeads, hamstrings, popliteal, calf, condyle
- 244: point, upper
- 245: blend, saddle, medialJoin, toSeat, toBelly, depthBlend, upperVolume, front, apron, underturn
- 295: influence
- 296: upperX
- 302: turn
- 313: leg_opening
- 326: a
- 331: degrees
- 340: arch_center_y, arch_center_z
- 341: arch_offsets
- 342: arch_offsets_ready
- 345: angle, radius
- 349: x, y
- 352: seat_sections
- 370: contour
- 371: i, k
- 376: theta
- 377: y
- 378: u
- 379: p
- 380: z, h
- 381: angle
- 382: radius
- 387: f
- 388: theta
- 389: y
- 390: u
- 391: p
- 392: z, h
- 393: angle
- 394: radius
- 399: theta
- 400: y
- 401: u
- 402: p
- 403: z, h
- 404: angle
- 405: radius
- 411: angle, old, depth, radius
- 420: span
- 421: t
- 433: p
- 434: y
- 437: h, z, r
- 440: coord
- 443: offset
- 444: influence
- 452: cosine, ax, h
- 453: front
- 457: cx, cz, dx, dh, thigh, belly, overlap, skin
- 469: under_seam
- 470: rear
- 474: section_y
- 475: peak
- 476: inset
- 477: breadth
- 478: medial
- 480: target
- 487: ax, fold_y
- 488: span
- 489: back
- 490: turn
- 495: cx, cz, medial
- 496: sewn
- 497: dx, dz, r
- 512: angle, end
- 513: cut
- 526: t
- 527: f, front, back
- 533: ax, height
- 534: reach
- 535: width
- 542: u
- 546: phi
- 556: d
- 557: front
- 558: angle
- 559: along
- 562: a
- 563: b
- 568: a
- 569: b
- 573: len
- 588: d
- 589: p
- 590: across
- 591: up
- 592: n
- 596: medial, ax, cut, ny, nz
- 597: seam
- 602: seam
- 608: anterior
- 609: over
- 624: theta
- 625: h
- 626: y
- 633: a, b
- 634: ny, nz, bow, relief, width
- 638: s
- 639: ny, nz, d, u
- 640: across, up, n
- 642: a
- 643: b
- 644: width
- 650: slope
- 651: limit
- 652: bow
- 654: ny
- 655: nz
- 656: relief
- 662: position
- 663: position
- 664: position
- 665: position
- 666: velocity
- 670: signed_u, absolute
- 671: angle
- 676: angle, sn, cs, y
- 677: width, front, back, x, pz, dy, dx, front_weight, relief, ax, rise, belly
- 678: rectus, midline, tendinous, oblique, furrow, abdominal_plane, pocket_width
- 679: hollow, lid_y, hood, lower_fold
- 713: ctx
- 718: start
- 719: finish
- 720: a
- 721: y
- 732: radii, hanging
- 740: center_z
- 741: fy
- 743: az
- 744: fa
- 745: i
- 746: u, v
- 747: k
- 748: lo
- 749: hi
- 755: rings, liners
- 756: supports, sn, cs
- 757: a, k, i
- 758: dy
- 759: radii
- 760: hanging
- 765: angle
- 771: y
- 772: t
- 775: side, leg
- 781: u
- 782: h
- 783: r
- 786: p
- 808: best
- 811: e
- 814: p
- 815: q
- 824: hull, surface, liner
- 827: dot
- 834: e
- 837: p, q
- 838: px, pz, dx, dz
- 839: det
- 842: t
- 853: e
- 856: p, q
- 857: px, pz, dx, dz
- 858: det
- 861: t
- 869: bridge
- 871: padding
- 872: radii
- 875: radii
- 884: slope
- 885: hanging
- 887: hanging
- 892: width, front, back, depth, offset, a, b, disc
- 903: skin
- 904: layers
- 905: top
- 910: r, span
- 911: chord
- 916: folds
- 930: ctx
- 931: sector, f
- 932: amount
- 933: phase
- 934: base, drop
- 936: a
- 937: sx, cz
- 939: panel_sag
- 940: hip_curve, width
- 941: depth
- 942: radius, nx, nz
- 943: front
- 944: waist_top
- 945: seam_y
- 946: hem_balance
- 947: y
- 949: support
- 950: lip
- 951: gutter
- 952: valley
- 953: available
- 954: separation
- 955: r
- 956: fitted
- 963: rows, cols, count, ic, base
- 964: vertices
- 965: indices
- 966: i, j, k
- 970: vertices
- 972: indices
- 975: vertices
- 976: indices
- 980: u, v
- 981: p
- 982: o
- 983: position
- 984: position
- 985: position
- 986: normal
- 987: uv
- 988: uv
- 989: detail
- 994: a, b, q
- 1009: i
- 1012: ia, ib, ic
- 1013: a, b, c
- 1014: pa
- 1016: n
- 1029: v
- 1030: n
- 1032: normal
- 1033: normal
- 1034: normal
- 1039: scene
- 1040: left, right, yoke, abdomen
- 1041: first, i, j
- 1046: detail
- 1051: detail
- 1058: u
- 1059: v
- 1060: start
- 1061: finish
- 1062: vertex
- 1063: uv
- 1064: detail
- 1072: u
- 1073: vertex
- 1074: uv
- 1075: uv
- 1076: detail
- 1082: scene
- 1083: ctx
- 1091: sim_phases
- 1092: sim_rest
- 1093: col
- 1098: u
- 1099: v
- 1110: cols
- 1111: grid
- 1112: saddle_cols
- 1113: vertex_normals
- 1114: id, index
- 1123: ia
- 1124: ib
- 1125: ic
- 1126: a, b, c
- 1127: pa, pb, pc, face_normal
- 1153: left, right, down, up
- 1154: p, across, vertical, normal, axis, wale
- 1155: attribute
- 1156: blend
- 1160: leg
- 1161: local
- 1162: row
- 1163: column
- 1164: left_column
- 1165: right_column
- 1166: base
- 1175: local
- 1176: row
- 1177: column
- 1178: base
- 1196: node_id
- 1199: node
- 1202: face_index
- 1206: face
- 1207: a
- 1208: b
- 1209: c
- 1210: pa
- 1211: pb
- 1212: pc
- 1213: face_normal
- 1233: blend
- 1236: rest_wale
- 1237: rest_wale
- 1238: rest_wale
- 1239: rise_weave
- 1240: rise_weave
- 1241: rise_weave
- 1248: scene
- 1249: cols, rows
- 1250: grid, leg_count
- 1251: saddle_cols, saddle_rows
- 1252: saddle_count, total
- 1253: index_capacity
- 1254: saddle_start
- 1255: saddle_end
- 1256: sections
- 1257: section_theta, section_y
- 1258: leg, j, i, cursor, row
- 1259: particles
- 1260: stock_uv
- 1261: stock_attributes
- 1262: stock_indices
- 1265: stock_vertex_count
- 1268: side
- 1269: base
- 1273: id
- 1274: u, v
- 1275: p
- 1277: stock_uv
- 1278: stock_uv
- 1283: u
- 1284: theta
- 1285: a, b
- 1288: stock_indices
- 1289: stock_indices
- 1290: stock_indices
- 1291: stock_indices
- 1292: stock_indices
- 1293: stock_indices
- 1299: theta
- 1307: f
- 1308: theta
- 1316: theta
- 1325: base
- 1329: id
- 1330: f, arch
- 1331: x
- 1332: lift
- 1333: p
- 1334: lift
- 1337: stock_uv
- 1338: stock_uv
- 1344: a, b
- 1345: stock_indices
- 1346: stock_indices
- 1347: stock_indices
- 1348: stock_indices
- 1349: stock_indices
- 1350: stock_indices
- 1353: stock_index_count

**巨集／enum 常數**
`PROFILE_COUNT ((unsigned)`、`TORSO_COUNT ((unsigned)`、`ARCH_COUNT ((unsigned)`、`TORSO_HEIGHT`、`LOWER_ABDOMEN_Y`、`NAVEL_HEIGHT`、`TORSO_FRAME_TOP (NAVEL_HEIGHT + .170f)`、`TORSO_MESH_TOP (TORSO_FRAME_TOP + .038f)`、`PI_F`、`SQRT_HALF`、`SILK_SADDLE_ANGLE (0.75f * PI_F)`、`SILK_TIGHTS_TOP`、`SILK_SADDLE_COURSE (114.0f * TORSO_HEIGHT / 140.0f)`、`OPENING_COUNT ((unsigned)`、`ARCH_SAMPLES`、`SEAT_COUNT ((unsigned)`、`SKIRT_HULL_Y`、`SKIRT_HULL_A`、`SKIRT_MIN_Y`、`SKIRT_MAX_Y`

### `src/geometry.h`

**函數定義（行號）**
- 無

**變數宣告（行號：識別字）**
- 無

**巨集／enum 常數**
`SILK_GEOMETRY_H`

### `src/jobs.c`

**函數定義（行號）**
- 33 `silk_worker_main(opaque)`
- 69 `silk_jobs_init(worker_count)`
- 106 `silk_jobs_submit(fn, argument)`
- 127 `silk_jobs_wait()`
- 138 `silk_jobs_shutdown()`

**變數宣告（行號：識別字）**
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

**巨集／enum 常數**
`SILK_JOB_QUEUE_CAPACITY`、`SILK_MAX_WORKERS`

### `src/jobs.h`

**函數定義（行號）**
- 無

**變數宣告（行號：識別字）**
- 無

**巨集／enum 常數**
`SILK_JOBS_H`

### `src/main.c`

**函數定義（行號）**
- 5 `WinMain(instance, previous, command_line, show)`

**變數宣告（行號：識別字）**
- 3: g_app
- 7: frequency, previous_time, current_time
- 8: message
- 21: instance
- 22: drag_index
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

**巨集／enum 常數**
無

### `src/renderer.c`

**函數定義（行號）**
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
- 143 `silk_camera_overview_height(r)`
- 152 `silk_camera_height(r)`
- 157 `silk_camera_target_y(r)`
- 162 `silk_mat_orthographic_lh(out, width, height, near_z, far_z)`
- 172 `silk_update_camera(r, cb, tint)`
- 198 `silk_create_shader_blob(file, entry, target, blob)`
- 233 `silk_create_buffer(r, label, bytes, bind_flags, usage, cpu_access, initial, out)`
- 264 `silk_create_mesh_buffers(r, label, mesh, vb, ib)`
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

**變數宣告（行號：識別字）**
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

**巨集／enum 常數**
`SAFE_RELEASE(p)`、`SILK_CAMERA_BASE_DISTANCE`、`SILK_CAMERA_BASE_HEIGHT`

### `src/renderer.h`

**函數定義（行號）**
- 無

**變數宣告（行號：識別字）**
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

**巨集／enum 常數**
`SILK_RENDERER_H`、`COBJMACROS`、`WIN32_LEAN_AND_MEAN`

### `src/renderer_draw.c`

**函數定義（行號）**
- 8 `silk_dispatch_cloth(r, scene, dt, elapsed, drag_index, drag_origin, drag_point, drag_enabled)`
- 98 `silk_draw_textile(r, vb, ib, index_count, vertex_shader, pixel_shader, tint, transparent)`
- 135 `silk_draw_skirt(r, tint)`
- 141 `silk_draw_hem(r, tint)`
- 146 `silk_draw_waistband(r, tint)`
- 152 `silk_draw_solid(r, vb, ib, index_count, tint)`
- 179 `silk_renderer_draw(r, scene, dt, elapsed, drag_index, drag_origin, drag_point, drag_enabled)`

**變數宣告（行號：識別字）**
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

**巨集／enum 常數**
無

### `src/renderer_internal.h`

**函數定義（行號）**
- 無

**變數宣告（行號：識別字）**
- 無

**巨集／enum 常數**
`SILK_RENDERER_INTERNAL_H`

### `src/renderer_pick.c`

**函數定義（行號）**
- 5 `silk_dot3(a, b)`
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

**變數宣告（行號：識別字）**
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

**巨集／enum 常數**
`SILK_CAMERA_BASE_DISTANCE`、`SILK_CAMERA_BASE_HEIGHT`

### `src/resource.h`

**函數定義（行號）**
- 無

**變數宣告（行號：識別字）**
- 6: SILK_RESOURCE_SKIN_PHOTO
- 888: SILK_RESOURCE_SKIN_DERMIS

**巨集／enum 常數**
`SILK_RESOURCE_H`、`SILK_RESOURCE_SKIN_PHOTO_SIZE (sizeof(SILK_RESOURCE_SKIN_PHOTO)`、`SILK_RESOURCE_SKIN_GRAIN_SIZE (sizeof(SILK_RESOURCE_SKIN_GRAIN)`、`SILK_RESOURCE_SKIN_DERMIS_SIZE (sizeof(SILK_RESOURCE_SKIN_DERMIS)`

### `src/resources.c`

**函數定義（行號）**
- 19 `silk_resource_hresult_ok(operation, hr)`
- 31 `silk_resource_log_invalid(operation)`
- 40 `silk_wic_set_failure(error, error_capacity, name, step, hr)`
- 59 `silk_wic_check(error, error_capacity, name, step, hr)`
- 68 `silk_create_wic_texture(r, factory, name, filename, texture, srv, error, error_capacity)`
- 246 `silk_load_skin_textures(r, error, error_capacity)`
- 311 `silk_release_skin_textures(r)`

**變數宣告（行號：識別字）**
- 23: message
- 33: message
- 69: factory
- 70: name
- 71: filename
- 72: texture
- 73: srv
- 74: error
- 77: decoder
- 78: frame
- 79: converter
- 80: pixels, row_buffer
- 81: row_bytes
- 82: width, height, support, row
- 83: pixel_bytes
- 84: desc
- 85: initial
- 86: hr
- 87: success
- 88: generate_mips
- 103: filename, NULL, GENERIC_READ, WICDecodeMetadataCacheOnLoad
- 156: top
- 157: bottom
- 178: Width
- 179: Height
- 180: ArraySize
- 181: Format
- 182: Count
- 183: Usage
- 184: BindFlags
- 185: MipLevels
- 188: MipLevels
- 190: MiscFlags
- 196: pSysMem
- 197: SysMemPitch
- 205: context, texture, u, NULL, pixels, row_bytes
- 214: diagnostic
- 233: diagnostic
- 248: factory
- 249: hr
- 250: result
- 251: com_initialized

**巨集／enum 常數**
`SAFE_RELEASE(p)`

### `src/resources.h`

**函數定義（行號）**
- 無

**變數宣告（行號：識別字）**
- 無

**巨集／enum 常數**
`SILK_RESOURCES_H`

### `src/scene.c`

**函數定義（行號）**
- 10 `silk_scene_is_complete(scene)`
- 44 `silk_scene_build(scene)`
- 84 `silk_scene_destroy(scene)`

**變數宣告（行號：識別字）**
- 13: vertex_count
- 19: stock_indices
- 30: index_count
- 36: indices
- 46: body_submitted, hosiery_submitted

**巨集／enum 常數**
無

### `src/scene_internal.h`

**函數定義（行號）**
- 無

**變數宣告（行號：識別字）**
- 無

**巨集／enum 常數**
`SILK_SCENE_INTERNAL_H`

### `src/silk.h`

**函數定義（行號）**
- 無

**變數宣告（行號：識別字）**
- 無

**巨集／enum 常數**
`SILK_H`

### `src/silk_types.h`

**函數定義（行號）**
- 無

**變數宣告（行號：識別字）**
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

**巨集／enum 常數**
`SILK_TYPES_H`、`SILK_SOCK_U`、`SILK_SKIRT_RENDER_U`、`SILK_SKIRT_RENDER_V`、`SILK_SKIRT_SIM_U`、`SILK_SKIRT_SIM_V`、`SILK_SOCK_V`、`SILK_GRID_VERTS ((SILK_SOCK_U + 1u)`、`SILK_LEG_PARTICLE_COUNT (2u * SILK_GRID_VERTS)`、`SILK_SADDLE_U`、`SILK_SADDLE_V`、`SILK_SADDLE_VERTS ((SILK_SADDLE_U + 1u)`、`SILK_PARTICLE_COUNT (SILK_LEG_PARTICLE_COUNT + SILK_SADDLE_VERTS)`、`SILK_PI`、`SILK_PICK_NONE`、`SILK_PICK_STOCKING`、`SILK_PICK_SKIRT`、`SILK_PICK_BLOCKED`
