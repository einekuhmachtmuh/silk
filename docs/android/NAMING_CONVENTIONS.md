# 命名規範（Android C / GLSL）

> **狀態：專案規範。** 本文件規範本專案自行定義的識別字；Android NDK、Vulkan、GLSL、SPIR-V、編譯器及標準函式庫規格要求的外部名稱不在改名範圍內。
>
> 適用範圍：`src/`、Android platform adapter、`shaders/`、`tests/`、`tools/` 中的 C、標頭檔及 GLSL for Vulkan。新增程式碼直接遵守；既有程式碼依第 8 節逐步遷移。

## 0. 先記住這七條

| 類別 | 規則 | 範例 |
|---|---|---|
| C 函式 | `silk_<module>_<verb>_<object>` | `silk_renderer_create_buffer` |
| C 區域變數、參數、結構成員 | `lower_snake_case` | `particle_count` |
| C 型別 | `SilkPascalCase` | `SilkParticle` |
| C 巨集、enum 成員 | `SILK_UPPER_SNAKE_CASE` | `SILK_STOCKING_GRID_U` |
| 檔案 | `lower_snake_case` | `renderer_draw.c` |
| GLSL 結構型別 | `SilkPascalCase` | `SilkStitchNode` |
| GLSL 函式、變數、資源 | `lower_snake_case` | `patch_weight`、`source_particles` |

- 專案自行定義的函式、檔案範圍變數及巨集必須具有 `silk` 專案／模組識別。
- 不使用 lowerCamelCase、PascalCase 函式名稱、匈牙利式型別前綴或無意義縮寫。
- `static` 表達 C 的檔案內部連結；不要再用 `_internal`、`_private` 或 `_static` 字尾重複表示可見範圍。
- `const` 不會改變變數命名格式：一般變數仍使用 `lower_snake_case`。
- 命名修改不得改變演算法、資料布局、資源綁定、數值或執行效果。

## 1. C 函式

### 1.1 固定語法

```c
silk_<module>_<verb>_<object>
```

順序固定為「專案前綴 → 模組 → 動作 → 受詞」。受詞若已由動作與模組清楚表達，可以省略；不得為了湊格式而加入無意義字詞。

| 不建議 | 建議 | 原因 |
|---|---|---|
| `silk_load_skin_textures` | `silk_resources_load_skin_textures` | 補足資源模組 |
| `silk_create_window` | `silk_win32_create_window` | 指明 Win32 模組 |
| `silk_prepare_arch_offsets` | `silk_geometry_prepare_arch_offsets` | 指明幾何模組 |
| `skirt_add` | `silk_skirt_add_node` | 補專案前綴及受詞 |
| `PatchWeight` | `patch_weight` | GLSL 函式也採 snake_case |

公開函式與 `static` 私有函式都使用相同的模組前綴。私有性由 `static` 決定，不靠名稱猜測。

### 1.2 動作詞

同一語意固定使用同一動詞：

| 動詞 | 用途 |
|---|---|
| `init` | 初始化呼叫者提供、已存在的物件 |
| `create` | 建立新物件或 GPU／系統資源 |
| `destroy` | 結束物件生命週期並釋放其所擁有的資源 |
| `release` | 釋放指定資源或引用，不暗示摧毀整個模組 |
| `build` | 建構幾何、拓撲或衍生資料 |
| `update` | 更新既有狀態 |
| `set` / `get` | 設定／讀取單一屬性 |
| `find` / `pick` | 搜尋符合條件的資料／進行場景拾取 |
| `resolve` | 依規則推導結果或解決狀態 |
| `validate` | 驗證輸入、狀態或布局 |
| `begin` / `end` | 開始／結束一段操作 |
| `submit` / `wait` | 提交工作／等待工作完成 |

不要混用 `init` 與 `create`，也不要把 `destroy`、`release` 當成同義詞。動詞應描述實際行為，不可只描述呼叫者希望得到的結果。

### 1.3 模組前綴

| 檔案／責任 | 函式前綴 |
|---|---|
| `main.c` 的 Win32 程式進入點 | 保留 `WinMain` |
| `win32_app.c` | `silk_win32_` |
| `scene.c` | `silk_scene_` |
| `geometry.c` | `silk_geometry_` |
| `renderer.c`、`renderer_draw.c`、`renderer_pick.c` | `silk_renderer_` |
| `resources.c` | `silk_resources_` |
| `jobs.c` | `silk_jobs_` |
| `stitch.c` | `silk_stitch_` |
| `skirt.c` | `silk_skirt_` |
| `wool.c` | `silk_wool_` |
| `tools/shadercheck.c` | `silk_shadercheck_` |
| `tests/shader_checker.c` | `silk_shader_checker_`（build-time D3DCompile tool） |
| 測試輔助函式 | `silk_test_<area>_<action>` |

模組以前述程式碼責任為準，不單以呼叫者所在檔案決定。例如幾何建構函式即使由 `scene.c` 呼叫，仍屬於 `geometry` 模組。

## 2. C 型別、變數及巨集

### 2.1 型別

專案自有型別一律以 `Silk` 開頭，後接 PascalCase：

```c
SilkVec3
SilkMesh
SilkSceneData
SilkRenderer
SilkParticle
SilkStitchNode
SilkPickHit
```

- `struct`、`enum`、`union` 的 typedef 名稱遵守同一規則。
- 函式指標型別也使用 `SilkPascalCase`，名稱應表達用途，例如 `SilkJobCallback`；不使用 nginx 的 `_pt` 後綴。
- 不新增 `_t`、`_s`、`_pt` 型別字尾。這是本專案選擇的風格，不代表其他專案的後綴慣例錯誤。
- Windows／Direct3D 型別（例如 `HWND`、`HRESULT`、`ID3D11Buffer`）保留原名。

### 2.2 Enum

Enum 型別採 `SilkPascalCase`；成員使用全域唯一、可辨識所屬 enum 的大寫名稱：

```c
typedef enum SilkPickSurface
{
	SILK_PICK_SURFACE_NONE = 0,
	SILK_PICK_SURFACE_STOCKING = 1,
	SILK_PICK_SURFACE_SKIRT = 2,
	SILK_PICK_SURFACE_BLOCKED = 3
} SilkPickSurface;
```

不要使用 `NONE`、`ACTIVE`、`ERROR` 等缺乏專案及 enum 識別的通用成員名稱。

### 2.3 變數、參數及結構成員

一律使用 `lower_snake_case`。名稱應描述資料本身，而不是型別或暫時的實作方式。

| 不建議 | 建議 |
|---|---|
| `cnt`、`num` | `particle_count` |
| `idx` | `particle_index` |
| `pos`、`vel` | `position`、`velocity` |
| `dragPoint` | `drag_point` |
| `numVerts` | `vertex_count` |
| `bufferSize` | `buffer_size_bytes` |
| `g_pool` | `silk_jobs_pool`（檔案範圍狀態） |

建議採用的語意後綴：

| 後綴 | 意義 |
|---|---|
| `_count` | 元素數量 |
| `_index` | 陣列／表格索引；不可與物件識別碼混用 |
| `_id` | 穩定識別碼或 handle |
| `_offset` | 偏移量 |
| `_stride` | 元素／列步距 |
| `_size_bytes` | 位元組大小 |
| `_world`、`_local`、`_screen` | 座標所屬空間 |
| `_seconds`、`_milliseconds` | 時間單位 |
| `_radians`、`_degrees` | 角度單位 |

座標限定詞放在資料名稱之後，例如 `position_world`、`drag_target_local`。不同座標空間不可只共用一個含義不明的 `position`。

布林值使用狀態語意，例如 `drag_enabled`、`is_initialized`、`has_resource`。不得使用 `b`、`p` 等型別前綴。

數學推導及短迴圈可保留標準符號（`i`、`j`、`k`、`u`、`v`、`x`、`y`、`z`）。除此之外，避免 `a`、`b`、`p`、`q`、`tmp`、`data` 等在較長作用域內無法辨識用途的名稱。常見領域縮寫僅在上下文明確時保留，例如 `uv`、`gpu`、`cpu`、`srv`、`uav`。


#### Windows SDK 與其他平台相容性識別字

專案自行定義的識別字不得使用可能由作業系統 SDK、編譯器或其相依標頭宣告為 macro／相容性名稱的裸 token。尤其不得把 `near`、`far` 用作 C 的變數、參數、結構成員、函式、enum 成員或巨集名稱。

Windows 歷史相容性標頭可能將 `near`／`far` 定義為空 macro；當 `<windows.h>` 或間接包含的 Windows header 出現在同一 translation unit 時，preprocessor 會先替換識別字，可能把合法宣告變成語法錯誤。這不是要求把所有自然語言註解中的 near／far 改寫，也不是 C 語言本身把這兩個詞列為現代標準保留字；限制對象是專案自行定義的識別字。

請使用帶有明確領域語意的名稱，例如 `near_plane_distance`、`far_plane_distance`、`column_reference_angle` 或 `camera_far_clip_distance`。不得以在個別檔案中 `#undef near`／`#undef far` 或依賴 include 順序作為修補方式。平台 API 強制要求的外部識別字維持原樣。

### 2.4 檔案範圍狀態

- 全域變數應避免新增；優先把狀態放進其擁有者結構（例如 `SilkRenderer`、`SilkSceneData`、`SilkApp`）。
- 必須使用檔案範圍 `static` 狀態時，使用 `silk_<module>_<meaning>`，例如 `silk_jobs_pool`、`silk_jobs_is_ready`。
- 不使用 `g_`、`s_` 等匈牙利式或儲存期前綴；C 的 `static` 已表達連結範圍。

### 2.5 巨集與 include guard

本專案自有巨集一律使用 `SILK_<MODULE>_<NAME>` 的 UPPER_SNAKE_CASE。常數巨集、開關巨集、函式式巨集都遵循同一規則。

```c
#define SILK_STOCKING_GRID_U 128u
#define SILK_JOBS_QUEUE_CAPACITY 128u
#define SILK_RENDERER_SAFE_RELEASE(pointer) /* ... */
```

- 不新增 `PROFILE_COUNT`、`SAFE_RELEASE`、`WOOL_SIZE` 這類缺少專案前綴的名稱。
- 同一通用巨集若確實需要跨模組共用，才放入共用標頭並使用 `SILK_<NAME>`；否則使用模組前綴，避免不同翻譯單元各自定義同名巨集。
- `#ifndef` include guard 格式為 `SILK_<相對路徑>_H)，例如 `src/renderer_internal.h` 使用 `SILK_RENDERER_INTERNAL_H`。
- C 的一般 `const` 變數仍採小寫 snake_case；不要只因為它是 const 就改成全大寫。

## 3. GLSL for Vulkan

GLSL 專案自有識別字應與 C 命名規範一致；只有 GLSL／Vulkan／SPIR-V 外部規格名稱例外。

### 3.1 型別

使用 \`SilkPascalCase\`，並與對應的 C 資料型別採相同名稱：

\`\`\`glsl
struct SilkParticle
{
	vec4 position;
	vec4 velocity;
	vec4 rest;
};
\`\`\`

shader stage interface block／struct 亦使用 \`SilkPascalCase\`，例如 \`SilkVertexShaderInput\`、\`SilkFragmentShaderOutput\`。

### 3.2 函式、變數及資源

全部使用 \`lower_snake_case\`；不使用 lowerCamelCase、PascalCase 或泛用的 \`g\` 前綴。Descriptor、buffer、image、sampler 的專案端變數名稱應描述用途；set／binding 數值由 ABI manifest 固定，不編碼在識別字內。

| 現有名稱 | 規範名稱 |
|---|---|
| \`PatchWeight\` | \`patch_weight\` |
| \`StitchNodeNormal\` | \`stitch_node_normal\` |
| \`ResolveStitchNormal\` | \`resolve_stitch_normal\` |
| \`adjacentOffset\` | \`adjacent_offset\` |
| \`loadWeight\` | \`load_weight\` |
| \`worldPosition\` | \`world_position\` |
| \`gParticles\` | \`source_particles\` |
| \`gStitchNodes\` | \`stitch_nodes\` |
| \`gParticleCount\` | \`particle_count\` |

### 3.3 Shader entry point

專案自有入口函式採 \`<shader>_<stage>_main\`；stage suffix 使用完整、可辨識的小寫名稱，例如 \`hosiery_vertex_main\`、\`hosiery_fragment_main\`、\`stocking_compute_main\`。若 build pipeline 使用不同 entry-point convention，必須在 shader manifest 與 compiler command 固定，不得靠檔名推斷。

GLSL for Vulkan 的 entry point 通常以 \`main\` 為語言入口；如採 \`main\`，shader manifest 必須另列 shader module／stage／source path，避免多個 stage 的入口混淆。不可把 D3DCompile／HLSL entry-point 命名規則套用到 glslc。

### 3.4 不可改名的外部識別字

以下名稱由 GLSL／Vulkan／SPIR-V 規格定義，必須保持原樣：

- GLSL built-in variables／functions：\`gl_Position\`、\`gl_VertexIndex\`、\`gl_InstanceIndex\`、\`gl_FragCoord\`、\`gl_FrontFacing\`、\`dFdx\`、\`dFdy\`、\`fwidth\`。
- Layout qualifiers 與 interface qualifiers：\`set\`、\`binding\`、\`location\`、\`push_constant\`、\`std140\`、\`std430\`、\`offset\`。
- Vulkan／SPIR-V decorations、capabilities、execution models 與 storage classes。
- C／NDK／Vulkan public API 的外部函式、型別、旗標與結構成員。

專案自有變數可以改名，但不能因此改動 location、descriptor set／binding、push-constant range、storage layout、execution model 或 shader stage。

## 4. C 與 GLSL／SPIR-V 的跨語言一致性

凡是 C 與 GLSL 表示同一筆資料的欄位，欄位名稱、語意及 ABI mapping 都應可直接對照；但不得假設 C struct layout 與 GLSL interface／buffer layout 自動相同。

例如 C：

\`\`\`c
typedef struct SilkParticle
{
	float position[4];
	float velocity[4];
	float rest[4];
} SilkParticle;
\`\`\`

GLSL：

\`\`\`glsl
struct SilkParticle
{
	vec4 position;
	vec4 velocity;
	vec4 rest;
};
\`\`\`

跨語言對照規則：

1. C \`SilkParticle\` 對應 GLSL \`SilkParticle\`；其他共享型別亦採相同專案型別名稱。
2. 同一欄位保持相同 snake_case，例如 \`adjacent_offset\`、\`adjacent_count\`、\`load_weight\`、\`rest_wale\`、\`rise_weave\`。
3. Descriptor set／binding、push constants、vertex input／output locations、storage buffer layout 均由單一 ABI manifest 管理；C header、GLSL declarations 與 SPIR-V reflection 必須一致。
4. 命名相同不等於 ABI 相同。C／GLSL 的型別寬度、欄位順序、offset、array／matrix stride、alignment、padding 與 std140／std430 packing 必須由 reflection、\`sizeof\`／\`offsetof\`、\`_Static_assert\` 及 shader validation 核驗。
5. 不得為了命名整齊而移除 padding 欄位、重排欄位、改變型別，或改動 location／set／binding。
6. GLSL \`vec3\` 的 ABI alignment 不可只按 12-byte C array 推定；依實際 block layout 與 SPIR-V decorations 計算。

若一份資料沒有跨語言對應，仍按各自語言的一般規則命名，不必為了表面對稱而製造不存在的欄位。

## 5. 檔案與標頭檔

- C、標頭檔、GLSL 檔案名稱一律使用 `lower_snake_case`。
- 一個模組的多個翻譯單元以用途命名，例如 `renderer.c`、`renderer_draw.c`、`renderer_pick.c`；不要把函式名稱直接當檔名。
- `*_internal.h` 僅表示該標頭供模組內部使用；它不取代 include guard，也不要求函式名稱增加 `_internal`。
- include guard 使用第 2.5 節規則。
- 不為了命名統一任意拆分或合併模組；檔案邊界依資料擁有權、依賴方向及既有流程決定。

## 6. 與原始頁面及開源專案的比對結論

### 6.1 `silk.html`

本次重新檢查的原始檔 blob 為 `3d303ec2fd11c47990f9ad715b72a2d09ec246ec`。應區分打包的 Three.js 程式碼與專案自己的應用程式程式碼：前者有大量壓縮識別字，不應作為本專案命名範本。

原始應用程式使用 lowerCamelCase，例如 `createTextiles`、`sampleProfile`、`tightsGeometry`、`createLeg`、`beginGrab`、`legPatch`、`risePatch`、`updateMeshStrain`、`positionCamera`、`animate`。其動作與受詞清楚，適合保留為命名語意參考；但 JavaScript 的作用域與 C 的模組／連結範圍不同，因此原名不直接照搬。C 端以模組前綴補足原始單一應用程式腳本沒有的命名空間。

### 6.2 參考專案

| 專案 | 可借鑑之處 | 不直接照搬之處 |
|---|---|---|
| nginx | `ngx_`／`ngx_http_` 等完整模組前綴；識別字可看出歸屬 | nginx 的 `_t` 型別後綴、四空格、非 Allman 排版 |
| Quake／ioquake3 | `R_`、`CL_` 等子系統前綴；渲染與 client 區域容易辨認 | 歷史程式碼混有不同年代的大小寫與縮寫，並非完整一致的現代規範 |
| DarkPlaces | renderer、model 等子系統前綴 | `R_*` 函式與 snake_case 變數混合，不能整套套用 |
| raylib | C 函式庫的 PascalCase 函式與型別命名，是可行的另一種設計 | 與本專案既有 `silk_*` snake_case API 不連續 |

因此本專案採 nginx 的**模組命名空間原則**，採 raylib／其他引擎的**語意清楚原則**，但統一成自己的 snake_case／SilkPascalCase 規則。排版不跟隨 nginx：本分支 `.clang-format` 已明定 Tab 縮排及 Allman 大括號，應繼續遵循。

## 7. 不屬於本命名規範的名稱

下列名稱是外部介面或執行環境契約，不得只為風格一致就重新命名：

- Android NDK／GameActivity／NativeActivity callback、JNI entry 與系統要求的函式簽章。
- Android public NDK API、Vulkan API、AHardwareBuffer／ANativeWindow 等外部型別、旗標與結構成員。
- GLSL built-in、layout qualifier、Vulkan descriptor set／binding、SPIR-V decoration／execution model。
- 編譯器、標準函式庫、系統標頭及第三方程式庫公開識別字。

本專案自有的 Android callback／adapter 函式應採用模組前綴，例如 `silk_android_handle_command`、`silk_android_process_input_event`；不得改名 framework／JNI 要求的外部 entry signature。

## 8. 遷移與驗收

命名變更應獨立於數學、渲染、物理、GPU 排程或資源生命週期變更。採小批次遷移，不要一次執行無差別的全域取代。

每次改名至少完成以下檢查：

- [ ] 更新所有 C 宣告、定義、函式指標、呼叫點及相關標頭。
- [ ] 搜尋整個 repository，確認舊名稱沒有殘留；同時確認沒有誤改第三方及 Android／Vulkan 名稱。
- [ ] 若改動 GLSL，更新 shader manifest、glslc command、SPIR-V validation／reflection tests 及相關 CMake／Gradle 設定。
- [ ] 若涉及 C／GLSL 共用資料，核對欄位順序、型別、offset、stride、packing、padding、location、descriptor set／binding 與 SPIR-V decorations。
- [ ] 保留既有錯誤處理及資源釋放路徑；命名整理不得改變錯誤傳遞或生命週期。
- [ ] 使用 Android NDK／CMake／Gradle build、glslc、spirv-val、SPIR-V reflection 與測試流程驗證；不能只以搜尋不到舊名稱作為完成依據。
- [ ] 對非新檔案修改，檢查所有直接與間接引用者，不只檢查被改名的檔案。

只新增本文件不要求改動任何現有識別字。本規範生效後，新程式碼必須遵守；既有程式碼應在相關模組需要修改時依本規範遷移，避免為純命名而擴大功能變更風險。

## 9. 參考來源

以下均為官方文件或專案原始碼；本文件比較的是實際採用的命名模式，不將不同專案的整套程式風格視為可互換標準。

1. nginx, **Development Guide**（Code style、Types、Functions）：  
   https://nginx.org/en/docs/dev/development_guide.html
2. nginx 原始碼：  
   https://github.com/nginx/nginx/blob/master/src/core/ngx_core.h  
   https://github.com/nginx/nginx/blob/master/src/http/ngx_http_core_module.c
3. ioquake3 原始碼：  
   https://github.com/ioquake/ioq3/blob/main/code/client/cl_main.c  
   https://github.com/ioquake/ioq3/blob/main/code/renderercommon/tr_types.h
4. id Software Quake 原始碼：  
   https://github.com/id-Software/Quake/blob/master/WinQuake/r_main.c  
   https://github.com/id-Software/Quake/blob/master/WinQuake/r_local.h
5. DarkPlaces 原始碼：  
   https://github.com/DarkPlacesEngine/DarkPlaces/blob/master/gl_rmain.c  
   https://github.com/DarkPlacesEngine/DarkPlaces/blob/master/model_brush.c
6. raylib 原始碼（`raylib.h` 的專案說明及 API）：  
   https://github.com/raysan5/raylib/blob/master/src/raylib.h  
   https://github.com/raysan5/raylib/blob/master/examples/shaders/shaders_basic_lighting.c
7. 本專案原始頁面與排版設定（HTML 為 legacy reference；clang-format 只適用 C）：  
   https://github.com/einekuhmachtmuh/silk/blob/native-armv8-dev/silk.html  
   https://github.com/einekuhmachtmuh/silk/blob/native-armv8-dev/.clang-format

8. Khronos Group, GLSL specification and extensions: https://github.com/KhronosGroup/GLSL
9. Khronos Group, Vulkan Specification: https://registry.khronos.org/vulkan/specs/latest/html/vkspec.html
10. Android NDK, Vulkan: https://developer.android.com/ndk/guides/graphics
