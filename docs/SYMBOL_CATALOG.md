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
- 6: `SILK_RESOURCE_SKIN_PHOTO`
- 456：`silk_resource_skin_grain`、`SILK_RESOURCE_SKIN_DERMIS`

**巨集／enum 常數**
`SILK_RESOURCE_SKIN_PHOTO_SIZE`、`SILK_RESOURCE_SKIN_GRAIN_SIZE`、`SILK_RESOURCE_SKIN_DERMIS_SIZE`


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

## C（續）與 HLSL

### `src/skirt.c`

**函數定義（行號）**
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

**變數宣告（行號：識別字）**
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

**巨集／enum 常數／HLSL 結構型別**
`SKIRT_SECTORS`、`SKIRT_PHASES`、`SKIRT_SIM_U (SKIRT_SECTORS * SKIRT_PHASES)`、`SKIRT_SIM_V`、`SKIRT_SIM_COUNT (SKIRT_SIM_U * (SKIRT_SIM_V + 1u)`、`SKIRT_RENDER_U`、`SKIRT_RENDER_V`、`SKIRT_RENDER_STRIDE (SKIRT_RENDER_U + 1u)`、`SKIRT_HULL_Y`、`SKIRT_HULL_A`、`SKIRT_HULL_STRIDE (SKIRT_HULL_A + 1u)`、`SKIRT_HULL_MIN_Y`、`SKIRT_HULL_MAX_Y`、`SKIRT_CENTER_Z (-.048f)`、`SKIRT_TAU`、`SKIRT_FIXED_DT (1.0f / 90.0f)`、`SKIRT_WAIST_ROWS`、`SKIRT_WAIST_STRIDE`、`SilkSkirtLink`、`SilkSkirtPin`、`SilkSkirtSim`、`SilkSkirtFlushJob`、`(anonymous)`

### `src/skirt.h`

**函數定義（行號）**
- 無

**變數宣告（行號：識別字）**
- 7: dt
- 8: wind_time
- 9: wind_strength
- 10: stocking_active
- 11: stocking_held
- 12: stocking_origin

**巨集／enum 常數／HLSL 結構型別**
`SILK_SKIRT_H`

### `src/stitch.c`

**函數定義（行號）**
- 31 `silk_stitch_hash(x, y, z)`
- 40 `silk_stitch_edge_compare(left, right)`
- 50 `silk_stitch_face_compare(left, right)`
- 64 `silk_stitch_vertex(scene, table, mask, particle, node_count)`
- 103 `silk_stitch_build_topology(scene)`
- 290 `silk_stitch_build(scene)`
- 297 `silk_stitch_end_patch(scene)`
- 312 `silk_stitch_begin_patch(scene, particle_index, contact)`
- 371 `silk_stitch_destroy(scene)`

**變數宣告（行號：識別字）**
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

**巨集／enum 常數／HLSL 結構型別**
`SILK_STITCH_INVALID`、`SILK_STITCH_PATCH_RADIUS_X`、`SILK_STITCH_PATCH_RADIUS_Y`、`SILK_STITCH_PATCH_TOP`、`SilkStitchHashEntry`、`SilkStitchEdge`、`SilkStitchFaceRef`

### `src/stitch.h`

**函數定義（行號）**
- 無

**變數宣告（行號：識別字）**
- 無

**巨集／enum 常數／HLSL 結構型別**
`SILK_STITCH_H`

### `src/win32_app.c`

**函數定義（行號）**
- 6 `silk_clampf(value, lo, hi)`
- 11 `silk_window_proc(window, message, wparam, lparam)`
- 138 `silk_create_window(app)`
- 172 `silk_set_executable_directory()`

**變數宣告（行號：識別字）**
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

**巨集／enum 常數／HLSL 結構型別**
無

### `src/wool.c`

**函數定義（行號）**
- 21 `silk_wool_random(random)`
- 27 `silk_wool_channel(value)`
- 36 `silk_wool_blend(pixels, x, y, coverage, color)`
- 51 `silk_wool_stroke_copy(pixels, u, radius, offset_x, offset_y, color)`
- 120 `silk_wool_draw_fibre(pixels, x, y, dx, dy, bend, width, color)`

**變數宣告（行號：識別字）**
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

**巨集／enum 常數／HLSL 結構型別**
`SILK_WOOL_SIZE`、`SILK_WOOL_BYTES (SILK_WOOL_SIZE * SILK_WOOL_SIZE * 4u)`、`SILK_WOOL_CURVE_STEPS`、`SilkWoolPoint`、`SilkWoolRandom`

### `src/wool.h`

**函數定義（行號）**
- 無

**變數宣告（行號：識別字）**
- 無

**巨集／enum 常數／HLSL 結構型別**
`SILK_WOOL_H`

### `tests/resource_test.c`

**函數定義（行號）**
- 4 `silk_test_texture(name, texture, srv, expected_width, expected_height)`
- 31 `main()`

**變數宣告（行號：識別字）**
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

**巨集／enum 常數／HLSL 結構型別**
無

### `tests/stitch_test.c`

**函數定義（行號）**
- 5 `fail(message)`
- 11 `main()`

**變數宣告（行號：識別字）**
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

**巨集／enum 常數／HLSL 結構型別**
無

### `tests/wool_test.c`

**函數定義（行號）**
- 8 `WOOL_BYTES(void)`

**變數宣告（行號：識別字）**
- 12: first
- 13: second
- 14: i
- 15: proud_pixels
- 33: pixel

**巨集／enum 常數／HLSL 結構型別**
`WOOL_SIZE`、`WOOL_CHANNELS`、`WOOL_BYTES (WOOL_SIZE * WOOL_SIZE * WOOL_CHANNELS)`

### `tools/shadercheck.c`

**函數定義（行號）**
- 16 `validate_skirt_input_layout(test, bytecode)`
- 71 `compile_one(test)`
- 119 `shader_directory_from_executable(MAX_PATH)`
- 143 `main()`

**變數宣告（行號：識別字）**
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

**巨集／enum 常數／HLSL 結構型別**
`COBJMACROS`、`ShaderCase`

### `src/resource.h`

**函數定義（行號）**
- 無

**變數宣告（行號：識別字）**
- 6: SILK_RESOURCE_SKIN_PHOTO
- 888: SILK_RESOURCE_SKIN_DERMIS

**巨集／enum 常數／HLSL 結構型別**
`SILK_RESOURCE_H`、`SILK_RESOURCE_SKIN_PHOTO_SIZE (sizeof(SILK_RESOURCE_SKIN_PHOTO)`、`SILK_RESOURCE_SKIN_GRAIN_SIZE (sizeof(SILK_RESOURCE_SKIN_GRAIN)`、`SILK_RESOURCE_SKIN_DERMIS_SIZE (sizeof(SILK_RESOURCE_SKIN_DERMIS)`

### `shaders/cloth_cs.hlsl`

**函數定義（行號）**
- 68 `PatchWeight(id, anchorLeg)`
- 106 `StitchNodeNormal(nodeId, particleId)`
- 158 `CSMain(SV_DispatchThreadID)`

**變數宣告（行號：識別字）**
- 1: e
- 3: position
- 4: velocity
- 5: rest
- 7: e
- 9: representative
- 10: adjacentOffset
- 11: adjacentCount
- 12: faceOffset
- 13: faceCount
- 14: copyCount
- 15: weight
- 16: loadWeight
- 18: e
- 20: a
- 21: b
- 22: c
- 24: SourceParticles
- 25: StitchNodes
- 26: StitchParticleNode
- 27: StitchAdjacency
- 28: StitchFaces
- 29: DestinationParticles
- 31: ClothParameters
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
- 68: PatchWeight
- 70: leg
- 71: local
- 72: cols
- 73: row
- 74: column
- 79: chartColumn
- 80: u
- 81: deltaU
- 85: radius
- 86: circumference
- 87: reach
- 91: dx
- 92: dy
- 93: normalizedDistance
- 97: a
- 98: side
- 99: theta
- 106: StitchNodeNormal
- 108: node
- 109: across
- 110: vertical
- 111: normal
- 115: i
- 117: face
- 118: a
- 119: b
- 120: c
- 126: local
- 127: row
- 128: column
- 129: base
- 130: leftColumn
- 131: rightColumn
- 132: left
- 133: right
- 134: down
- 135: up
- 142: local
- 143: row
- 144: column
- 145: base
- 146: left
- 147: right
- 148: down
- 149: up
- 154: lengthSquared
- 160: id
- 163: particle
- 166: position
- 167: velocity
- 174: nodeId
- 177: position
- 178: velocity
- 182: node
- 185: position
- 186: velocity
- 191: representative
- 192: displacement
- 193: neighbourCoupling
- 194: k
- 196: adjacentId
- 197: adjacentNode
- 198: adjacent
- 202: target
- 205: normal
- 206: normalLoad
- 207: lift
- 208: slide
- 209: shear
- 210: outward
- 213: damping
- 214: force
- 215: velocity
- 216: nextPosition
- 217: position
- 218: velocity
- 223: legParticleCount
- 230: anchorLeg
- 231: weight
- 234: position
- 235: velocity
- 240: local
- 241: cols
- 242: row
- 243: column
- 244: chartColumn
- 245: base
- 246: leftColumn
- 247: rightColumn
- 248: left
- 249: right
- 250: down
- 251: up
- 253: restP
- 254: displacement
- 255: neighbourCoupling
- 256: other
- 257: otherDisplacement
- 284: target
- 287: damping
- 288: force
- 289: velocity
- 290: nextPosition
- 292: restAcross
- 293: restVertical
- 294: surfaceNormal
- 295: signedOffset
- 299: inward
- 304: position
- 305: velocity

**巨集／enum 常數／HLSL 結構型別**
`Particle`、`StitchNode`、`StitchFace`、`ClothParameters`

### `shaders/skirt.hlsl`

**函數定義（行號）**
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
- 124 `SkirtPSMain(input, SV_IsFrontFace)`
- 148 `HemPSMain(input, SV_IsFrontFace)`
- 160 `WaistbandPSMain(input, SV_IsFrontFace)`
- 174 `PilePSMain(input, SV_IsFrontFace)`

**變數宣告（行號：識別字）**
- 1: Camera
- 3: gMvp
- 4: gWorld
- 5: gCamera
- 6: gTint
- 9: gWool
- 10: gWoolSampler
- 12: t
- 14: POSITION, position
- 15: NORMAL, normal
- 16: TEXCOORD0, uv
- 19: t
- 21: SV_POSITION, position
- 22: TEXCOORD0, worldPosition
- 23: TEXCOORD1, normal
- 24: TEXCOORD2, uv
- 29: output
- 30: worldPosition
- 31: position
- 32: worldPosition
- 33: normal
- 34: uv
- 44: TAU
- 45: DARK_YARN
- 46: LIGHT_RIBBON
- 48: band
- 50: width
- 54: hash
- 61: noise
- 63: i
- 64: f
- 66: a
- 67: b
- 71: bell
- 73: t
- 77: keyLight
- 82: sightLine
- 87: tailoredDye
- 92: pileUV
- 98: flannel
- 100: uv
- 101: fibres
- 102: slope
- 104: gg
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
- 121: n
- 124: SV_TARGET, SkirtPSMain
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
- 148: SV_TARGET, HemPSMain
- 150: normal
- 153: dye
- 154: bound
- 155: turn
- 156: color
- 160: SV_TARGET, WaistbandPSMain
- 162: y
- 163: stitch
- 164: normal
- 167: dye
- 168: cloth
- 174: SV_TARGET, PilePSMain
- 176: normal
- 179: uv
- 180: fibre
- 181: width
- 182: edge
- 183: alpha
- 185: d
- 186: d
- 187: ribbon
- 188: dye
- 189: diffuse

**巨集／enum 常數／HLSL 結構型別**
`Camera`、`VSInput`、`VSOutput`

### `shaders/solid.hlsl`

**函數定義（行號）**
- 40 `VSMain(input)`
- 52 `keyLight()`
- 57 `edgeLight()`
- 62 `sightLine(worldPosition)`
- 67 `bell(x, center, width)`
- 73 `safeNormalize(value, fallback)`
- 79 `skinAtUV(outward, warmth, golden, dryness, u, tiles, offset, worldY)`
- 116 `skinReflection(N, V, L, roughness)`
- 130 `illuminateSkin(skin, worldPosition, contact, cavity)`
- 158 `lightTorso(color, N)`
- 166 `PSMain(input)`

**變數宣告（行號：識別字）**
- 1: Camera
- 3: gMvp
- 4: gWorld
- 5: gCamera
- 6: gTint
- 9: gDermis
- 10: gGrain
- 11: gPhoto
- 12: gSkinSampler
- 14: t
- 16: POSITION, position
- 17: NORMAL, normal
- 18: TEXCOORD0, uv
- 19: TEXCOORD1, detail
- 22: t
- 24: SV_POSITION, position
- 25: TEXCOORD0, worldPosition
- 26: TEXCOORD1, normal
- 27: TEXCOORD2, uv
- 28: TEXCOORD3, detail
- 31: r
- 33: color
- 34: normal
- 35: roughness
- 38: TAU
- 42: output
- 43: worldPosition
- 44: position
- 45: worldPosition
- 46: normal
- 47: uv
- 48: detail
- 52: keyLight
- 57: edgeLight
- 62: sightLine
- 67: bell
- 69: q
- 73: safeNormalize
- 75: lengthSquared
- 79: r
- 82: width, height
- 83: azimuth
- 84: coord
- 85: wide
- 86: field, broad, grainSample
- 87: ridge, slope, texel
- 88: blood, pigment, follicle
- 89: albedo, tangent, bitangent
- 90: skin
- 110: normal
- 111: color
- 112: roughness
- 116: skinReflection
- 118: H
- 119: nl
- 120: nv
- 121: nh
- 122: a2
- 123: d
- 124: distribution
- 125: visibility
- 126: fresnel
- 130: illuminateSkin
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
- 158: lightTorso
- 160: windowLight
- 166: SV_TARGET, PSMain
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

**巨集／enum 常數／HLSL 結構型別**
`Camera`、`VSInput`、`VSOutput`、`SkinLayer`

### `shaders/stocking.hlsl`

**函數定義（行號）**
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

**變數宣告（行號：識別字）**
- 1: Camera
- 3: gMvp
- 4: gWorld
- 5: gCamera
- 8: e
- 10: position
- 11: velocity
- 12: rest
- 14: e
- 16: representative
- 17: adjacentOffset
- 18: adjacentCount
- 19: faceOffset
- 20: faceCount
- 21: copyCount
- 22: weight
- 23: loadWeight
- 25: e
- 27: a
- 28: b
- 29: c
- 31: e
- 33: restWale
- 34: riseWeave
- 36: gParticles
- 37: gParticleStitchNodes
- 38: gStitchNodes
- 39: gStitchFaces
- 40: gStockAttributes
- 42: ResolveStitchNormal
- 44: nodeId
- 47: node
- 50: normal
- 51: i
- 53: face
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
- 75: t
- 77: TEXCOORD0, uv
- 78: SV_VertexID, vertexId
- 80: t
- 82: SV_POSITION, position
- 83: TEXCOORD0, worldPosition
- 84: TEXCOORD1, normal
- 85: TEXCOORD2, wale
- 86: TEXCOORD3, uv
- 87: TEXCOORD4, elongation
- 88: TEXCOORD5, riseChart
- 93: o
- 94: id
- 97: local
- 98: row
- 99: col
- 100: leftId
- 101: rightId
- 102: downId
- 103: upId
- 104: p
- 105: across
- 106: vertical
- 107: normal
- 108: attribute
- 110: wp
- 111: position
- 112: worldPosition
- 113: normal
- 114: wale
- 115: uv
- 116: elongation
- 117: riseChart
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
- 130: p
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
- 147: attribute
- 149: wp
- 150: position
- 151: worldPosition
- 152: normal
- 153: wale
- 154: uv
- 155: elongation
- 156: riseChart
- 159: hash21
- 165: noise2
- 167: i, f
- 172: band
- 174: width
- 177: knitDetail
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
- 191: stripReflection
- 193: H
- 194: slope
- 197: keyLight
- 201: edgeLight
- 205: sightLine
- 209: seatCavity
- 214: seatContact
- 216: ax
- 217: foldY
- 218: span
- 219: contact
- 225: SV_TARGET, PSMain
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

**巨集／enum 常數／HLSL 結構型別**
`Camera`、`Particle`、`StitchNode`、`StitchFace`、`StockAttribute`、`VSInput`、`VSOutput`

## C（續）：裙裝／針織／測試／工具與 HLSL

### `src/skirt.c`

**函數定義（行號）**
- 104 `skirt_clamp(x, a, b)`
- 109 `skirt_smooth(a, b, x)`
- 115 `skirt_add(a, b)`
- 121 `skirt_sub(a, b)`
- 127 `skirt_scale(a, s)`
- 133 `skirt_dot(a, b)`
- 138 `skirt_length(a)`
- 143 `skirt_cross(a, b)`
- 149 `skirt_normalize(v)`
- 162 `skirt_fold_slope(i, column)`
- 183 `skirt_fold_sample(x, column)`
- 202 `skirt_fold_depth(phase)`
- 207 `skirt_pleating(v)`
- 212 `skirt_node(column, row)`
- 217 `skirt_read_vertex(v)`
- 223 `skirt_write_vertex(v, p)`
- 230 `skirt_hull_sample(sim, x, y, z)`
- 251 `skirt_clear_contact(sim)`
- 256 `skirt_deposit(sim, x, y, z)`
- 291 `skirt_collide(sim, p, pad)`
- 307 `skirt_add_link(sim, a, b, stiffness)`
- 321 `skirt_compute_normals(mesh)`
- 373 `skirt_unwrap(value, near_value)`
- 378 `skirt_separate_panels(sim, mesh)`
- 448 `skirt_create_hem_mesh(sim, mesh)`
- 499 `skirt_update_hem_mesh(sim, outer, inner)`
- 555 `skirt_create_waistband(mesh)`
- 590 `skirt_waistband_top(nx, nz)`
- 596 `skirt_waist_support(sim, y, nx, nz)`
- 603 `skirt_fitted_waist_radius(sim, y, nx, nz)`
- 610 `skirt_update_waistband(sim, outer, band)`
- 654 `skirt_flush_range(opaque)`
- 673 `skirt_flush(sim, scene)`
- 705 `skirt_update_air(sim, time, strength)`
- 745 `skirt_step_fixed(sim, dt, wind_time, wind_strength, stocking_active, stocking_held, stocking_origin, stocking_target)`
- 884 `skirt_allocate(sim)`
- 915 `skirt_create_links(sim)`
- 938 `skirt_create_render_map(sim, mesh)`
- 970 `silk_skirt_init(scene, hull_radii, rest_positions)`
- 1054 `silk_skirt_destroy(scene)`
- 1095 `silk_skirt_begin_drag(scene, triangle, barycentric)`
- 1159 `silk_skirt_move_drag(scene, delta)`
- 1169 `silk_skirt_release_drag(scene)`
- 1179 `silk_skirt_update(scene, dt, wind_time, wind_strength, stocking_active, stocking_held, stocking_origin, stocking_target)`
- 1219 `silk_skirt_take_dirty(scene)`

**變數宣告（行號：識別字）**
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

**巨集／enum 常數／結構型別**
`SKIRT_SECTORS`、`SKIRT_PHASES`、`SKIRT_SIM_U (SKIRT_SECTORS * SKIRT_PHASES)`、`SKIRT_SIM_V`、`SKIRT_SIM_COUNT (SKIRT_SIM_U * (SKIRT_SIM_V + 1u)`、`SKIRT_RENDER_U`、`SKIRT_RENDER_V`、`SKIRT_RENDER_STRIDE (SKIRT_RENDER_U + 1u)`、`SKIRT_HULL_Y`、`SKIRT_HULL_A`、`SKIRT_HULL_STRIDE (SKIRT_HULL_A + 1u)`、`SKIRT_HULL_MIN_Y`、`SKIRT_HULL_MAX_Y`、`SKIRT_CENTER_Z (-.048f)`、`SKIRT_TAU`、`SKIRT_FIXED_DT (1.0f / 90.0f)`、`SKIRT_WAIST_ROWS`、`SKIRT_WAIST_STRIDE`、`SilkSkirtLink`、`SilkSkirtPin`、`SilkSkirtSim`、`SilkSkirtFlushJob`、`(anonymous)`

### `src/skirt.h`

**函數定義（行號）**
- 無

**變數宣告（行號：識別字）**
- 7: dt
- 8: wind_time
- 9: wind_strength
- 10: stocking_active
- 11: stocking_held
- 12: stocking_origin

**巨集／enum 常數／結構型別**
`SILK_SKIRT_H`

### `src/stitch.c`

**函數定義（行號）**
- 29 `silk_stitch_hash(x, y, z)`
- 38 `silk_stitch_edge_compare(left, right)`
- 48 `silk_stitch_face_compare(left, right)`
- 62 `silk_stitch_vertex(scene, table, mask, particle, node_count)`
- 101 `silk_stitch_build_topology(scene)`
- 288 `silk_stitch_build(scene)`
- 295 `silk_stitch_end_patch(scene)`
- 310 `silk_stitch_begin_patch(scene, particle_index, contact)`
- 369 `silk_stitch_destroy(scene)`

**變數宣告（行號：識別字）**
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

**巨集／enum 常數／結構型別**
`SILK_STITCH_INVALID`、`SILK_STITCH_PATCH_RADIUS_X`、`SILK_STITCH_PATCH_RADIUS_Y`、`SILK_STITCH_PATCH_TOP`、`SilkStitchHashEntry`、`SilkStitchEdge`、`SilkStitchFaceRef`

### `src/stitch.h`

**函數定義（行號）**
- 無

**變數宣告（行號：識別字）**
- 無

**巨集／enum 常數／結構型別**
`SILK_STITCH_H`

### `src/win32_app.c`

**函數定義（行號）**
- 4 `silk_clampf(value, lo, hi)`
- 9 `silk_window_proc(window, message, wparam, lparam)`
- 136 `silk_create_window(app)`
- 170 `silk_set_executable_directory()`

**變數宣告（行號：識別字）**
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

**巨集／enum 常數／結構型別**
無

### `src/wool.c`

**函數定義（行號）**
- 19 `silk_wool_random(random)`
- 25 `silk_wool_channel(value)`
- 34 `silk_wool_blend(pixels, x, y, coverage, color)`
- 49 `silk_wool_stroke_copy(pixels, u, radius, offset_x, offset_y, color)`
- 118 `silk_wool_draw_fibre(pixels, x, y, dx, dy, bend, width, color)`

**變數宣告（行號：識別字）**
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

**巨集／enum 常數／結構型別**
`SILK_WOOL_SIZE`、`SILK_WOOL_BYTES (SILK_WOOL_SIZE * SILK_WOOL_SIZE * 4u)`、`SILK_WOOL_CURVE_STEPS`、`SilkWoolPoint`、`SilkWoolRandom`

### `src/wool.h`

**函數定義（行號）**
- 無

**變數宣告（行號：識別字）**
- 無

**巨集／enum 常數／結構型別**
`SILK_WOOL_H`

### `tests/resource_test.c`

**函數定義（行號）**
- 2 `silk_test_texture(name, texture, srv, expected_width, expected_height)`
- 29 `main()`

**變數宣告（行號：識別字）**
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

**巨集／enum 常數／結構型別**
無

### `tests/stitch_test.c`

**函數定義（行號）**
- 3 `fail(message)`
- 9 `main()`

**變數宣告（行號：識別字）**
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

**巨集／enum 常數／結構型別**
無

### `tests/wool_test.c`

**函數定義（行號）**
- 8 `main()`

**變數宣告（行號：識別字）**
- 12: first
- 13: second
- 14: i
- 15: proud_pixels
- 33: pixel

**巨集／enum 常數／結構型別**
`WOOL_SIZE`、`WOOL_CHANNELS`、`WOOL_BYTES (WOOL_SIZE * WOOL_SIZE * WOOL_CHANNELS)`

### `tools/shadercheck.c`

**函數定義（行號）**
- 14 `validate_skirt_input_layout(test, bytecode)`
- 69 `compile_one(test)`
- 117 `shader_directory_from_executable(MAX_PATH)`
- 141 `main()`

**變數宣告（行號：識別字）**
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

**巨集／enum 常數／結構型別**
`COBJMACROS`、`ShaderCase`

### `shaders/cloth_cs.hlsl`

**函數定義（行號）**
- 66 `PatchWeight(id, anchorLeg)`
- 104 `StitchNodeNormal(nodeId, particleId)`

**變數宣告（行號：識別字）**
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
- 85: radius
- 86: circumference
- 87: reach
- 91: dx
- 92: dy
- 93: normalizedDistance
- 97: a
- 98: side
- 99: theta
- 109: across
- 110: vertical
- 111: normal
- 115: i
- 118: a
- 119: b
- 120: c
- 126: local
- 127: row
- 128: column
- 129: base
- 130: leftColumn
- 131: rightColumn
- 132: left
- 133: right
- 134: down
- 135: up
- 142: local
- 143: row
- 144: column
- 145: base
- 146: left
- 147: right
- 148: down
- 149: up
- 154: lengthSquared
- 160: id
- 174: nodeId
- 192: displacement
- 193: neighbourCoupling
- 194: k
- 196: adjacentId
- 202: target
- 205: normal
- 206: normalLoad
- 207: lift
- 208: slide
- 209: shear
- 210: outward
- 213: damping
- 214: force
- 215: velocity
- 216: nextPosition
- 223: legParticleCount
- 230: anchorLeg
- 231: weight
- 240: local
- 241: cols
- 242: row
- 243: column
- 244: chartColumn
- 245: base
- 246: leftColumn
- 247: rightColumn
- 248: left
- 249: right
- 250: down
- 251: up
- 253: restP
- 254: displacement
- 255: neighbourCoupling
- 257: otherDisplacement
- 284: target
- 287: damping
- 288: force
- 289: velocity
- 290: nextPosition
- 292: restAcross
- 293: restVertical
- 294: surfaceNormal
- 295: signedOffset
- 299: inward

**巨集／enum 常數／結構型別**
`Particle`、`StitchNode`、`StitchFace`、`ClothParameters`

### `shaders/skirt.hlsl`

**函數定義（行號）**
- 25 `SkirtVSMain(input)`
- 36 `PileVSMain(input)`
- 46 `band(phase)`
- 52 `hash(p)`
- 59 `noise(p)`
- 69 `bell(x, center, radius)`
- 75 `keyLight()`
- 80 `sightLine()`
- 85 `tailoredDye(uv, original)`
- 90 `pileUV(cloth)`
- 96 `flannel(dye, chart, normal, pile, occlusion)`
- 122 `SkirtPSMain(input, SV_IsFrontFace)`
- 146 `HemPSMain(input, SV_IsFrontFace)`
- 158 `WaistbandPSMain(input, SV_IsFrontFace)`
- 172 `PilePSMain(input, SV_IsFrontFace)`

**變數宣告（行號：識別字）**
- 3: gMvp
- 4: gWorld
- 5: gCamera
- 6: gTint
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

**巨集／enum 常數／結構型別**
`Camera`、`VSInput`、`VSOutput`

### `shaders/solid.hlsl`

**函數定義（行號）**
- 38 `VSMain(input)`
- 50 `keyLight()`
- 55 `edgeLight()`
- 60 `sightLine(worldPosition)`
- 65 `bell(x, center, width)`
- 71 `safeNormalize(value, fallback)`
- 77 `skinAtUV(outward, warmth, golden, dryness, u, tiles, offset, worldY)`
- 114 `skinReflection(N, V, L, roughness)`
- 128 `illuminateSkin(skin, worldPosition, contact, cavity)`
- 156 `lightTorso(color, N)`
- 164 `PSMain(input)`

**變數宣告（行號：識別字）**
- 3: gMvp
- 4: gWorld
- 5: gCamera
- 6: gTint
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

**巨集／enum 常數／結構型別**
`Camera`、`VSInput`、`VSOutput`、`SkinLayer`

### `shaders/stocking.hlsl`

**函數定義（行號）**
- 40 `ResolveStitchNormal(particleId, fallback)`
- 89 `VSMain(input)`
- 158 `hash21(p)`
- 164 `noise2(p)`
- 171 `band(phase)`
- 176 `knitDetail(uv)`
- 190 `stripReflection(L, V, N, wale, course, width, lengthwise)`
- 196 `keyLight()`
- 200 `edgeLight()`
- 204 `sightLine(worldPosition)`
- 208 `seatCavity(p)`
- 213 `seatContact(p, normal)`
- 223 `PSMain(input)`

**變數宣告（行號：識別字）**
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

**巨集／enum 常數／結構型別**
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

**函數定義（行號）**
- 24 `run_formatter(command, source)`
- 42 `prettier_command()`
- 53 `format_html(source)`
- 57 `hide(pattern, value)`
- 59 `replace(match)`
- 100 `format_css(source)`
- 103 `replace(match)`
- 120 `format_glsl_literals(source)`
- 141 `format_scripts(source)`
- 145 `replace(match)`
- 193 `validate_scripts(source)`
- 213 `main()`

**變數宣告／賦值目標（行號）**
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

## Shell

### `scripts/build.sh`

**函數定義**
- 無函數定義

**變數**
- 14: target
- 21: mode
- 24: mode

**參數／外部環境輸入**
- positional parameter：`$1`（build mode）
- `gcc -dumpmachine` 的輸出寫入 `target`
- 編譯旗標由 Makefile 與 MinGW UCRT 工具鏈提供

## Makefile

### `Makefile`

**Make 變數**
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

**規則／目標（不是函數）**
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

**工作流程欄位與設定（行號）**
- 1: name = Windows UCRT64 Make build
- 2: on = push:
- 5: branches = [main, native-d3d11-foundation]
- 6: pull_request = branches: [main]
- 8: permissions = contents: write
- 11: jobs = build:
- 15: defaults = run:
- 17: shell = msys2 {0}
- 18: steps = - uses: actions/checkout@v4
- 21: with = python-version: "3.12"
- 24: with = node-version: "22"
- 27: with = msystem: UCRT64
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
- 76: with = name: silk-native-windows-ucrt64
- 78: path = dist/
- 80: if = github.event_name == 'push' && github.ref == 'refs/heads/native-d3d11-foundation'
- 81: shell = pwsh
- 82: run = |

**GitHub Actions expression**


> YAML 本身沒有一般函數定義；`steps`、`env`、`matrix`、`with` 等是工作流程結構／參數欄位，不列作程式函數。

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
