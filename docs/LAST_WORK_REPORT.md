# Last Work Report — native-armv8-dev

Date: 2026-12-25

## Work target

Investigate and correct the reported failure in the pre-build source consistency check:

`CPU HOSIERY sorting must preserve the legacy yaw expression.`

Branch: `native-armv8-dev`

## Findings

- `scripts/build.sh:42` invokes `bash scripts/check_android_env.sh --build`. Its reported exit status and stack are correct propagation of the preflight failure, not the defect.
- `scripts/check_android_env.sh` sets `CHECK_PHASE="repository source, assets and build-graph consistency checks"` at line 203. The failing assertion was at line 434 before the correction.
- The source line in `src/renderer_scene.c` is correct:
  `right_near_score = 0.78 * sin(yaw) + 0.10 * cos(yaw);`
- The checker used `grep -q`, which selects basic regular expressions, while escaping the addition operator as `\\+`. GNU grep interprets that BRE extension as one-or-more repetition, not a literal plus. Consequently the valid source line was rejected.
- The legacy formula is confirmed in `silk.html:41761`: `const rightIsNear = .78 * Math.sin(angle) + .10 * Math.cos(angle) > 0;`. `docs/android/legacy/SILK_REF.md` §4.4 documents the far/near mapping for `createLeg(-1)` and `createLeg(1)`. The native C helper retains the coefficients, sign decision and side-role mapping.
- Existing host regression `silk_test_renderer_hosiery_order()` covers default yaw, quarter yaw, half-turn, roll invariance and near-vertical pitch.
- A scan of escaped regex operators in the checker found one other plus escape at the `APP_CONLYFLAGS` assertion. It uses `grep -E`; that ERE pattern was independently tested and succeeds. The malformed BRE assertion was the only reported false negative.

## Source change

File changed:

- `scripts/check_android_env.sh`: changed the HOSIERY source assertion to fixed-string matching:
  `grep -Fq -- 'right_near_score = 0.78 * sin(yaw) + 0.10 * cos(yaw)'`.
  Added a brief comment documenting why this must be a literal source-text check.

No renderer, camera, simulation, shader, asset, Android.mk, package metadata or build orchestration source was changed.

Source commit:

- `95810a1530ee7aca7fcbe0db22ef6fc5605236d5` — [Fix HOSIERY source assertion grep mode](https://github.com/einekuhmachtmuh/silk/commit/95810a1530ee7aca7fcbe0db22ef6fc5605236d5)

## Recursive impact review

- The checker still requires the exact coefficient/operator source expression, so a genuine future change to the legacy ordering rule still fails preflight.
- Fixed-string mode prevents shell/grep regex syntax from changing the mathematical expression being asserted.
- The legacy-compatible C source and its tests are unchanged.
- `scripts/build.sh:42` remains the correct single preflight call; no error-trap, exit-status or diagnostic behavior was altered.
- The separate `APP_CONLYFLAGS` ERE check was not changed because its behavior was reproduced successfully.
- `tests/compile.log` and `tests/debug.log` were read as required and not modified.

## Verification and limitations

Executed in the available GNU grep 3.11 / Bash environment:

1. Reproduced the old BRE assertion returning status 1 against the exact C expression.
2. Confirmed the new `grep -Fq` assertion returns status 0 against that expression.
3. Confirmed the separate ERE `APP_CONLYFLAGS += -O3` assertion still returns status 0.
4. Ran `bash -n` on the edited assertion snippet successfully.

Not executed:

- The complete `bash -n scripts/check_android_env.sh` check against a local checkout.
- The complete `scripts/check_android_env.sh --build` preflight.
- The Android NDK build, APK packaging/signing, installation, device launch or Vulkan validation.

The current execution lacks the pinned Android NDK/SDK environment and a local repository checkout. Therefore the corrected predicate is verified, but the complete preflight has not been marked PASS. The previous `tests/compile.log` (114 lines) and `tests/debug.log` (187 lines) are historical Windows build and Xiaomi Android 12 device evidence; they do not validate this checker change or the current HEAD.

## Documentation

- Appended §42 to `docs/android/WORK_STATUS.md` with cause, source/legacy comparison, fix and verification boundary.
- Replaced `docs/LAST_WORK_REPORT.md` with this report.

