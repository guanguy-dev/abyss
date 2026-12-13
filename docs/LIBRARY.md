# ABYSS standard library

**220765 functions**, built from `lib/core.ab` (hand written) and `lib/gen/*.ab` (generated families).

Link it with `-l build/libabyss.abi`. Every symbol listed here can be called directly:

```asm
    mov r0, #48
    mov r1, #18
    call gcd_u32_5
```

ABI for every function: arguments in `r0..r3`, result in `r0`, `r0-r5` volatile, `r6-r13` preserved.

## Families

| family | functions | what it does | example symbol |
|---|---:|---|---|
| `addk*` | 2048 | truncated add with a baked-in constant | `addk_u8_1` |
| `subk*` | 2048 | truncated subtract with a baked-in constant | `subk_u8_1` |
| `mulk*` | 2048 | truncated multiply with a baked-in constant | `mulk_u8_1` |
| `clamp*` | 3968 | clamp a value into a compile-time range | `clamp_u8_0_82` |
| `clampk*` | 8192 | symmetric clamp to [-n, n] | `clampk_i8_1` |
| `gcd*` | 1024 | greatest common divisor, Euclid with a seeded offset | `gcd_u32_1` |
| `isqrt*` | 1024 | integer square root, restoring bit method | `isqrt_u32_1` |
| `rotl*` | 504 | rotate left by a fixed amount | `rotl_u8_1` |
| `rotr*` | 504 | rotate right by a fixed amount | `rotr_u8_1` |
| `bfx*` | 512 | extract a bitfield (offset, width) | `bfx_u8_0_1` |
| `bfi*` | 512 | insert a bitfield (offset, width) | `bfi_u8_0_1` |
| `mix*` | 81920 | constant-tuned integer avalanche mixer | `mix_u32_k1` |
| `fnv*` | 2048 |  | `fnv1a32_k1` |
| `djb*` | 1024 |  | `djb2_k1` |
| `sum*` | 1024 | byte stream sum with a seed | `sum8_k1` |
| `xor*` | 1024 | byte stream xor accumulator with a seed | `xor8_k1` |
| `fill_*` | 256 | fill a buffer with one of 256 byte values | `fill_0` |
| `crc*` | 65 |  | `crc8_tab_0` |
| `itoa_b*` | 35 | integer to string in a fixed base | `itoa_b2` |
| `utoa_b*` | 35 | integer to string, unsigned interpretation | `utoa_b2` |
| `q*` | 384 | fixed point multiply / divide in Q(int).(frac) | `q8_8_mul` |
| `vec_add*` | 16 | element-wise buffer operation over a fixed window | `vec_add_u8_8` |
| `vec_sub*` | 16 | element-wise buffer operation over a fixed window | `vec_sub_u8_8` |
| `vec_or*` | 16 | element-wise buffer operation over a fixed window | `vec_or_u8_8` |
| `vec_xor*` | 16 | element-wise buffer operation over a fixed window | `vec_xor_u8_8` |
| `sat*` | 3072 | saturating add or subtract with a baked-in constant | `sat_i8_add_k1` |
| `blend*` | 16384 | blend two integers with a constant and a rotation | `blend_u8_k1` |
| `affine*` | 16384 | affine transform x*a + b with both constants baked in | `affine_u8_k1` |
| `poly*` | 16384 |  | `poly2_u32_k1` |
| `scaleq*` | 7808 | scale by n / 2^s using a shift, exact | `scaleq_u32_3_s8` |
| `wrap*` | 16384 | reduce into [0, N) with the modulus baked in | `wrap_u8_mod1` |
| `satmul*` | 8192 | multiply then saturate, never wraps | `satmul_u8_k1` |
| `thresh*` | 8192 | threshold compare, branch free, result 0 or 1 | `thresh_u32_k1` |
| `ema*` | 4096 | exponential moving average, alpha baked in | `ema_u32_a1` |
| `paritymask*` | 1024 | parity of a masked value | `paritymask_u8_m1` |
| `revb*` | 48 | byte reverse plus shift, endian helper | `revb_u16_s0` |
| `gray*` | 256 |  | `gray8_0` |
| `dot*` | 1024 | dot product over a fixed buffer length | `dot_u8_len2` |
| `fir*` | 256 | multiply accumulate over N taps | `fir_u32_taps2` |
| `bn_add_limbs*` | 256 | limb wise big integer primitives | `bn_add_limbs1` |
| `bn_sub_limbs*` | 256 | limb wise big integer primitives | `bn_sub_limbs1` |
| `bn_or_limbs*` | 256 | limb wise big integer primitives | `bn_or_limbs1` |
| `bn_xor_limbs*` | 256 | limb wise big integer primitives | `bn_xor_limbs1` |
| `mask*` | 248 | keep the low N bits, width safe | `mask_u8_b1` |
| `unit_conv_*` | 512 | linear unit conversion with a baked ratio | `unit_conv_1` |
| `geo_scale_*` | 1024 | squared distance helper scaled by a constant | `geo_scale_1` |
| `rangefold*` | 8190 | fold a value into [N, 3N] | `rangefold_u8_k1` |

## Naming

| token | meaning |
|---|---|
| `u8 u16 u32 u64` | unsigned, result truncated to that width |
| `i8 i16 i32 i64` | signed, result sign-extended from that width |
| `_k<N>` | the family constant is N |
| `_<lo>_<hi>` | the family range is lo..hi |
| `_b<base>` | integer base (2..36) |
| `q<I>_<F>_mul` | Q(I).(F) fixed point multiply |

## Complete index

### addk (2048)

`addk_u8_1`, `addk_u8_2`, `addk_u8_3`, `addk_u8_4`, `addk_u8_5`, `addk_u8_6`, `addk_u8_7`, `addk_u8_8`, `addk_u8_9`, `addk_u8_10`, `addk_u8_11`, `addk_u8_12`, `addk_u8_13`, `addk_u8_14`, `addk_u8_15`, `addk_u8_16`, `addk_u8_17`, `addk_u8_18`, `addk_u8_19`, `addk_u8_20`, `addk_u8_21`, `addk_u8_22`, `addk_u8_23`, `addk_u8_24`, `addk_u8_25`, `addk_u8_26`, `addk_u8_27`, `addk_u8_28`, `addk_u8_29`, `addk_u8_30`, `addk_u8_31`, `addk_u8_32`, `addk_u8_33`, `addk_u8_34`, `addk_u8_35`, `addk_u8_36`, `addk_u8_37`, `addk_u8_38`, `addk_u8_39`, `addk_u8_40` … *and 2008 more*

### subk (2048)

`subk_u8_1`, `subk_u8_2`, `subk_u8_3`, `subk_u8_4`, `subk_u8_5`, `subk_u8_6`, `subk_u8_7`, `subk_u8_8`, `subk_u8_9`, `subk_u8_10`, `subk_u8_11`, `subk_u8_12`, `subk_u8_13`, `subk_u8_14`, `subk_u8_15`, `subk_u8_16`, `subk_u8_17`, `subk_u8_18`, `subk_u8_19`, `subk_u8_20`, `subk_u8_21`, `subk_u8_22`, `subk_u8_23`, `subk_u8_24`, `subk_u8_25`, `subk_u8_26`, `subk_u8_27`, `subk_u8_28`, `subk_u8_29`, `subk_u8_30`, `subk_u8_31`, `subk_u8_32`, `subk_u8_33`, `subk_u8_34`, `subk_u8_35`, `subk_u8_36`, `subk_u8_37`, `subk_u8_38`, `subk_u8_39`, `subk_u8_40` … *and 2008 more*

### mulk (2048)

`mulk_u8_1`, `mulk_u8_2`, `mulk_u8_3`, `mulk_u8_4`, `mulk_u8_5`, `mulk_u8_6`, `mulk_u8_7`, `mulk_u8_8`, `mulk_u8_9`, `mulk_u8_10`, `mulk_u8_11`, `mulk_u8_12`, `mulk_u8_13`, `mulk_u8_14`, `mulk_u8_15`, `mulk_u8_16`, `mulk_u8_17`, `mulk_u8_18`, `mulk_u8_19`, `mulk_u8_20`, `mulk_u8_21`, `mulk_u8_22`, `mulk_u8_23`, `mulk_u8_24`, `mulk_u8_25`, `mulk_u8_26`, `mulk_u8_27`, `mulk_u8_28`, `mulk_u8_29`, `mulk_u8_30`, `mulk_u8_31`, `mulk_u8_32`, `mulk_u8_33`, `mulk_u8_34`, `mulk_u8_35`, `mulk_u8_36`, `mulk_u8_37`, `mulk_u8_38`, `mulk_u8_39`, `mulk_u8_40` … *and 2008 more*

### clamp (3968)

`clamp_u8_0_82`, `clamp_u8_0_164`, `clamp_u8_0_246`, `clamp_u8_0_328`, `clamp_u8_0_410`, `clamp_u8_0_492`, `clamp_u8_0_574`, `clamp_u8_0_55`, `clamp_u8_0_656`, `clamp_u8_0_129`, `clamp_u8_0_738`, `clamp_u8_0_203`, `clamp_u8_0_820`, `clamp_u8_0_277`, `clamp_u8_0_902`, `clamp_u8_0_351`, `clamp_u8_0_984`, `clamp_u8_0_425`, `clamp_u8_0_1066`, `clamp_u8_0_499`, `clamp_u8_0_1148`, `clamp_u8_0_573`, `clamp_u8_0_1230`, `clamp_u8_0_647`, `clamp_u8_-463_0`, `clamp_u8_-463_82`, `clamp_u8_-463_-389`, `clamp_u8_-463_164`, `clamp_u8_-463_-315`, `clamp_u8_-463_246`, `clamp_u8_-463_-241`, `clamp_u8_-463_328`, `clamp_u8_-463_-167`, `clamp_u8_-463_410`, `clamp_u8_-463_-93`, `clamp_u8_-463_492`, `clamp_u8_-463_-19`, `clamp_u8_-463_574`, `clamp_u8_-463_55`, `clamp_u8_-463_656` … *and 3928 more*

### clampk (8192)

`clampk_i8_1`, `clampk_i8_2`, `clampk_i8_3`, `clampk_i8_4`, `clampk_i8_5`, `clampk_i8_6`, `clampk_i8_7`, `clampk_i8_8`, `clampk_i8_9`, `clampk_i8_10`, `clampk_i8_11`, `clampk_i8_12`, `clampk_i8_13`, `clampk_i8_14`, `clampk_i8_15`, `clampk_i8_16`, `clampk_i8_17`, `clampk_i8_18`, `clampk_i8_19`, `clampk_i8_20`, `clampk_i8_21`, `clampk_i8_22`, `clampk_i8_23`, `clampk_i8_24`, `clampk_i8_25`, `clampk_i8_26`, `clampk_i8_27`, `clampk_i8_28`, `clampk_i8_29`, `clampk_i8_30`, `clampk_i8_31`, `clampk_i8_32`, `clampk_i8_33`, `clampk_i8_34`, `clampk_i8_35`, `clampk_i8_36`, `clampk_i8_37`, `clampk_i8_38`, `clampk_i8_39`, `clampk_i8_40` … *and 8152 more*

### gcd (1024)

`gcd_u32_1`, `gcd_u32_2`, `gcd_u32_3`, `gcd_u32_4`, `gcd_u32_5`, `gcd_u32_6`, `gcd_u32_7`, `gcd_u32_8`, `gcd_u32_9`, `gcd_u32_10`, `gcd_u32_11`, `gcd_u32_12`, `gcd_u32_13`, `gcd_u32_14`, `gcd_u32_15`, `gcd_u32_16`, `gcd_u32_17`, `gcd_u32_18`, `gcd_u32_19`, `gcd_u32_20`, `gcd_u32_21`, `gcd_u32_22`, `gcd_u32_23`, `gcd_u32_24`, `gcd_u32_25`, `gcd_u32_26`, `gcd_u32_27`, `gcd_u32_28`, `gcd_u32_29`, `gcd_u32_30`, `gcd_u32_31`, `gcd_u32_32`, `gcd_u32_33`, `gcd_u32_34`, `gcd_u32_35`, `gcd_u32_36`, `gcd_u32_37`, `gcd_u32_38`, `gcd_u32_39`, `gcd_u32_40` … *and 984 more*

### isqrt (1024)

`isqrt_u32_1`, `isqrt_u32_2`, `isqrt_u32_3`, `isqrt_u32_4`, `isqrt_u32_5`, `isqrt_u32_6`, `isqrt_u32_7`, `isqrt_u32_8`, `isqrt_u32_9`, `isqrt_u32_10`, `isqrt_u32_11`, `isqrt_u32_12`, `isqrt_u32_13`, `isqrt_u32_14`, `isqrt_u32_15`, `isqrt_u32_16`, `isqrt_u32_17`, `isqrt_u32_18`, `isqrt_u32_19`, `isqrt_u32_20`, `isqrt_u32_21`, `isqrt_u32_22`, `isqrt_u32_23`, `isqrt_u32_24`, `isqrt_u32_25`, `isqrt_u32_26`, `isqrt_u32_27`, `isqrt_u32_28`, `isqrt_u32_29`, `isqrt_u32_30`, `isqrt_u32_31`, `isqrt_u32_32`, `isqrt_u32_33`, `isqrt_u32_34`, `isqrt_u32_35`, `isqrt_u32_36`, `isqrt_u32_37`, `isqrt_u32_38`, `isqrt_u32_39`, `isqrt_u32_40` … *and 984 more*

### rotl (504)

`rotl_u8_1`, `rotl_u8_2`, `rotl_u8_3`, `rotl_u8_4`, `rotl_u8_5`, `rotl_u8_6`, `rotl_u8_7`, `rotl_u8_8`, `rotl_u8_9`, `rotl_u8_10`, `rotl_u8_11`, `rotl_u8_12`, `rotl_u8_13`, `rotl_u8_14`, `rotl_u8_15`, `rotl_u8_16`, `rotl_u8_17`, `rotl_u8_18`, `rotl_u8_19`, `rotl_u8_20`, `rotl_u8_21`, `rotl_u8_22`, `rotl_u8_23`, `rotl_u8_24`, `rotl_u8_25`, `rotl_u8_26`, `rotl_u8_27`, `rotl_u8_28`, `rotl_u8_29`, `rotl_u8_30`, `rotl_u8_31`, `rotl_u8_32`, `rotl_u8_33`, `rotl_u8_34`, `rotl_u8_35`, `rotl_u8_36`, `rotl_u8_37`, `rotl_u8_38`, `rotl_u8_39`, `rotl_u8_40` … *and 464 more*

### rotr (504)

`rotr_u8_1`, `rotr_u8_2`, `rotr_u8_3`, `rotr_u8_4`, `rotr_u8_5`, `rotr_u8_6`, `rotr_u8_7`, `rotr_u8_8`, `rotr_u8_9`, `rotr_u8_10`, `rotr_u8_11`, `rotr_u8_12`, `rotr_u8_13`, `rotr_u8_14`, `rotr_u8_15`, `rotr_u8_16`, `rotr_u8_17`, `rotr_u8_18`, `rotr_u8_19`, `rotr_u8_20`, `rotr_u8_21`, `rotr_u8_22`, `rotr_u8_23`, `rotr_u8_24`, `rotr_u8_25`, `rotr_u8_26`, `rotr_u8_27`, `rotr_u8_28`, `rotr_u8_29`, `rotr_u8_30`, `rotr_u8_31`, `rotr_u8_32`, `rotr_u8_33`, `rotr_u8_34`, `rotr_u8_35`, `rotr_u8_36`, `rotr_u8_37`, `rotr_u8_38`, `rotr_u8_39`, `rotr_u8_40` … *and 464 more*

### bfx (512)

`bfx_u8_0_1`, `bfx_u8_0_2`, `bfx_u8_0_3`, `bfx_u8_0_4`, `bfx_u8_0_5`, `bfx_u8_0_6`, `bfx_u8_0_7`, `bfx_u8_0_8`, `bfx_u8_1_1`, `bfx_u8_1_2`, `bfx_u8_1_3`, `bfx_u8_1_4`, `bfx_u8_1_5`, `bfx_u8_1_6`, `bfx_u8_1_7`, `bfx_u8_1_8`, `bfx_u8_2_1`, `bfx_u8_2_2`, `bfx_u8_2_3`, `bfx_u8_2_4`, `bfx_u8_2_5`, `bfx_u8_2_6`, `bfx_u8_2_7`, `bfx_u8_2_8`, `bfx_u8_3_1`, `bfx_u8_3_2`, `bfx_u8_3_3`, `bfx_u8_3_4`, `bfx_u8_3_5`, `bfx_u8_3_6`, `bfx_u8_3_7`, `bfx_u8_3_8`, `bfx_u8_4_1`, `bfx_u8_4_2`, `bfx_u8_4_3`, `bfx_u8_4_4`, `bfx_u8_4_5`, `bfx_u8_4_6`, `bfx_u8_4_7`, `bfx_u8_4_8` … *and 472 more*

### bfi (512)

`bfi_u8_0_1`, `bfi_u8_0_2`, `bfi_u8_0_3`, `bfi_u8_0_4`, `bfi_u8_0_5`, `bfi_u8_0_6`, `bfi_u8_0_7`, `bfi_u8_0_8`, `bfi_u8_1_1`, `bfi_u8_1_2`, `bfi_u8_1_3`, `bfi_u8_1_4`, `bfi_u8_1_5`, `bfi_u8_1_6`, `bfi_u8_1_7`, `bfi_u8_1_8`, `bfi_u8_2_1`, `bfi_u8_2_2`, `bfi_u8_2_3`, `bfi_u8_2_4`, `bfi_u8_2_5`, `bfi_u8_2_6`, `bfi_u8_2_7`, `bfi_u8_2_8`, `bfi_u8_3_1`, `bfi_u8_3_2`, `bfi_u8_3_3`, `bfi_u8_3_4`, `bfi_u8_3_5`, `bfi_u8_3_6`, `bfi_u8_3_7`, `bfi_u8_3_8`, `bfi_u8_4_1`, `bfi_u8_4_2`, `bfi_u8_4_3`, `bfi_u8_4_4`, `bfi_u8_4_5`, `bfi_u8_4_6`, `bfi_u8_4_7`, `bfi_u8_4_8` … *and 472 more*

### mix (81920)

`mix_u32_k1`, `mix_u32_k2`, `mix_u32_k3`, `mix_u32_k4`, `mix_u32_k5`, `mix_u32_k6`, `mix_u32_k7`, `mix_u32_k8`, `mix_u32_k9`, `mix_u32_k10`, `mix_u32_k11`, `mix_u32_k12`, `mix_u32_k13`, `mix_u32_k14`, `mix_u32_k15`, `mix_u32_k16`, `mix_u32_k17`, `mix_u32_k18`, `mix_u32_k19`, `mix_u32_k20`, `mix_u32_k21`, `mix_u32_k22`, `mix_u32_k23`, `mix_u32_k24`, `mix_u32_k25`, `mix_u32_k26`, `mix_u32_k27`, `mix_u32_k28`, `mix_u32_k29`, `mix_u32_k30`, `mix_u32_k31`, `mix_u32_k32`, `mix_u32_k33`, `mix_u32_k34`, `mix_u32_k35`, `mix_u32_k36`, `mix_u32_k37`, `mix_u32_k38`, `mix_u32_k39`, `mix_u32_k40` … *and 81880 more*

### fnv (2048)

`fnv1a32_k1`, `fnv1a32_k2`, `fnv1a32_k3`, `fnv1a32_k4`, `fnv1a32_k5`, `fnv1a32_k6`, `fnv1a32_k7`, `fnv1a32_k8`, `fnv1a32_k9`, `fnv1a32_k10`, `fnv1a32_k11`, `fnv1a32_k12`, `fnv1a32_k13`, `fnv1a32_k14`, `fnv1a32_k15`, `fnv1a32_k16`, `fnv1a32_k17`, `fnv1a32_k18`, `fnv1a32_k19`, `fnv1a32_k20`, `fnv1a32_k21`, `fnv1a32_k22`, `fnv1a32_k23`, `fnv1a32_k24`, `fnv1a32_k25`, `fnv1a32_k26`, `fnv1a32_k27`, `fnv1a32_k28`, `fnv1a32_k29`, `fnv1a32_k30`, `fnv1a32_k31`, `fnv1a32_k32`, `fnv1a32_k33`, `fnv1a32_k34`, `fnv1a32_k35`, `fnv1a32_k36`, `fnv1a32_k37`, `fnv1a32_k38`, `fnv1a32_k39`, `fnv1a32_k40` … *and 2008 more*

### djb (1024)

`djb2_k1`, `djb2_k2`, `djb2_k3`, `djb2_k4`, `djb2_k5`, `djb2_k6`, `djb2_k7`, `djb2_k8`, `djb2_k9`, `djb2_k10`, `djb2_k11`, `djb2_k12`, `djb2_k13`, `djb2_k14`, `djb2_k15`, `djb2_k16`, `djb2_k17`, `djb2_k18`, `djb2_k19`, `djb2_k20`, `djb2_k21`, `djb2_k22`, `djb2_k23`, `djb2_k24`, `djb2_k25`, `djb2_k26`, `djb2_k27`, `djb2_k28`, `djb2_k29`, `djb2_k30`, `djb2_k31`, `djb2_k32`, `djb2_k33`, `djb2_k34`, `djb2_k35`, `djb2_k36`, `djb2_k37`, `djb2_k38`, `djb2_k39`, `djb2_k40` … *and 984 more*

### sum (1024)

`sum8_k1`, `sum8_k2`, `sum8_k3`, `sum8_k4`, `sum8_k5`, `sum8_k6`, `sum8_k7`, `sum8_k8`, `sum8_k9`, `sum8_k10`, `sum8_k11`, `sum8_k12`, `sum8_k13`, `sum8_k14`, `sum8_k15`, `sum8_k16`, `sum8_k17`, `sum8_k18`, `sum8_k19`, `sum8_k20`, `sum8_k21`, `sum8_k22`, `sum8_k23`, `sum8_k24`, `sum8_k25`, `sum8_k26`, `sum8_k27`, `sum8_k28`, `sum8_k29`, `sum8_k30`, `sum8_k31`, `sum8_k32`, `sum8_k33`, `sum8_k34`, `sum8_k35`, `sum8_k36`, `sum8_k37`, `sum8_k38`, `sum8_k39`, `sum8_k40` … *and 984 more*

### xor (1024)

`xor8_k1`, `xor8_k2`, `xor8_k3`, `xor8_k4`, `xor8_k5`, `xor8_k6`, `xor8_k7`, `xor8_k8`, `xor8_k9`, `xor8_k10`, `xor8_k11`, `xor8_k12`, `xor8_k13`, `xor8_k14`, `xor8_k15`, `xor8_k16`, `xor8_k17`, `xor8_k18`, `xor8_k19`, `xor8_k20`, `xor8_k21`, `xor8_k22`, `xor8_k23`, `xor8_k24`, `xor8_k25`, `xor8_k26`, `xor8_k27`, `xor8_k28`, `xor8_k29`, `xor8_k30`, `xor8_k31`, `xor8_k32`, `xor8_k33`, `xor8_k34`, `xor8_k35`, `xor8_k36`, `xor8_k37`, `xor8_k38`, `xor8_k39`, `xor8_k40` … *and 984 more*

### fill_ (256)

`fill_0`, `fill_1`, `fill_2`, `fill_3`, `fill_4`, `fill_5`, `fill_6`, `fill_7`, `fill_8`, `fill_9`, `fill_10`, `fill_11`, `fill_12`, `fill_13`, `fill_14`, `fill_15`, `fill_16`, `fill_17`, `fill_18`, `fill_19`, `fill_20`, `fill_21`, `fill_22`, `fill_23`, `fill_24`, `fill_25`, `fill_26`, `fill_27`, `fill_28`, `fill_29`, `fill_30`, `fill_31`, `fill_32`, `fill_33`, `fill_34`, `fill_35`, `fill_36`, `fill_37`, `fill_38`, `fill_39` … *and 216 more*

### crc (65)

`crc8_tab_0`, `crc8_tab_1`, `crc8_tab_2`, `crc8_tab_3`, `crc8_tab_4`, `crc8_tab_5`, `crc8_tab_6`, `crc8_tab_7`, `crc8_tab_8`, `crc8_tab_9`, `crc8_tab_10`, `crc8_tab_11`, `crc8_tab_12`, `crc8_tab_13`, `crc8_tab_14`, `crc8_tab_15`, `crc8_tab_16`, `crc8_tab_17`, `crc8_tab_18`, `crc8_tab_19`, `crc8_tab_20`, `crc8_tab_21`, `crc8_tab_22`, `crc8_tab_23`, `crc8_tab_24`, `crc8_tab_25`, `crc8_tab_26`, `crc8_tab_27`, `crc8_tab_28`, `crc8_tab_29`, `crc8_tab_30`, `crc8_tab_31`, `crc8_tab_32`, `crc8_tab_33`, `crc8_tab_34`, `crc8_tab_35`, `crc8_tab_36`, `crc8_tab_37`, `crc8_tab_38`, `crc8_tab_39` … *and 25 more*

### itoa_b (35)

`itoa_b2`, `itoa_b3`, `itoa_b4`, `itoa_b5`, `itoa_b6`, `itoa_b7`, `itoa_b8`, `itoa_b9`, `itoa_b10`, `itoa_b11`, `itoa_b12`, `itoa_b13`, `itoa_b14`, `itoa_b15`, `itoa_b16`, `itoa_b17`, `itoa_b18`, `itoa_b19`, `itoa_b20`, `itoa_b21`, `itoa_b22`, `itoa_b23`, `itoa_b24`, `itoa_b25`, `itoa_b26`, `itoa_b27`, `itoa_b28`, `itoa_b29`, `itoa_b30`, `itoa_b31`, `itoa_b32`, `itoa_b33`, `itoa_b34`, `itoa_b35`, `itoa_b36`

### utoa_b (35)

`utoa_b2`, `utoa_b3`, `utoa_b4`, `utoa_b5`, `utoa_b6`, `utoa_b7`, `utoa_b8`, `utoa_b9`, `utoa_b10`, `utoa_b11`, `utoa_b12`, `utoa_b13`, `utoa_b14`, `utoa_b15`, `utoa_b16`, `utoa_b17`, `utoa_b18`, `utoa_b19`, `utoa_b20`, `utoa_b21`, `utoa_b22`, `utoa_b23`, `utoa_b24`, `utoa_b25`, `utoa_b26`, `utoa_b27`, `utoa_b28`, `utoa_b29`, `utoa_b30`, `utoa_b31`, `utoa_b32`, `utoa_b33`, `utoa_b34`, `utoa_b35`, `utoa_b36`

### q (384)

`q8_8_mul`, `q8_8_div`, `q8_9_mul`, `q8_9_div`, `q8_10_mul`, `q8_10_div`, `q8_11_mul`, `q8_11_div`, `q8_12_mul`, `q8_12_div`, `q8_13_mul`, `q8_13_div`, `q8_14_mul`, `q8_14_div`, `q8_15_mul`, `q8_15_div`, `q9_8_mul`, `q9_8_div`, `q9_9_mul`, `q9_9_div`, `q9_10_mul`, `q9_10_div`, `q9_11_mul`, `q9_11_div`, `q9_12_mul`, `q9_12_div`, `q9_13_mul`, `q9_13_div`, `q9_14_mul`, `q9_14_div`, `q9_15_mul`, `q9_15_div`, `q10_8_mul`, `q10_8_div`, `q10_9_mul`, `q10_9_div`, `q10_10_mul`, `q10_10_div`, `q10_11_mul`, `q10_11_div` … *and 344 more*

### vec_add (16)

`vec_add_u8_8`, `vec_add_u8_16`, `vec_add_u8_32`, `vec_add_u8_64`, `vec_add_u16_8`, `vec_add_u16_16`, `vec_add_u16_32`, `vec_add_u16_64`, `vec_add_u32_8`, `vec_add_u32_16`, `vec_add_u32_32`, `vec_add_u32_64`, `vec_add_u64_8`, `vec_add_u64_16`, `vec_add_u64_32`, `vec_add_u64_64`

### vec_sub (16)

`vec_sub_u8_8`, `vec_sub_u8_16`, `vec_sub_u8_32`, `vec_sub_u8_64`, `vec_sub_u16_8`, `vec_sub_u16_16`, `vec_sub_u16_32`, `vec_sub_u16_64`, `vec_sub_u32_8`, `vec_sub_u32_16`, `vec_sub_u32_32`, `vec_sub_u32_64`, `vec_sub_u64_8`, `vec_sub_u64_16`, `vec_sub_u64_32`, `vec_sub_u64_64`

### vec_or (16)

`vec_or_u8_8`, `vec_or_u8_16`, `vec_or_u8_32`, `vec_or_u8_64`, `vec_or_u16_8`, `vec_or_u16_16`, `vec_or_u16_32`, `vec_or_u16_64`, `vec_or_u32_8`, `vec_or_u32_16`, `vec_or_u32_32`, `vec_or_u32_64`, `vec_or_u64_8`, `vec_or_u64_16`, `vec_or_u64_32`, `vec_or_u64_64`

### vec_xor (16)

`vec_xor_u8_8`, `vec_xor_u8_16`, `vec_xor_u8_32`, `vec_xor_u8_64`, `vec_xor_u16_8`, `vec_xor_u16_16`, `vec_xor_u16_32`, `vec_xor_u16_64`, `vec_xor_u32_8`, `vec_xor_u32_16`, `vec_xor_u32_32`, `vec_xor_u32_64`, `vec_xor_u64_8`, `vec_xor_u64_16`, `vec_xor_u64_32`, `vec_xor_u64_64`

### sat (3072)

`sat_i8_add_k1`, `sat_i8_sub_k1`, `sat_i8_add_k2`, `sat_i8_sub_k2`, `sat_i8_add_k3`, `sat_i8_sub_k3`, `sat_i8_add_k4`, `sat_i8_sub_k4`, `sat_i8_add_k5`, `sat_i8_sub_k5`, `sat_i8_add_k6`, `sat_i8_sub_k6`, `sat_i8_add_k7`, `sat_i8_sub_k7`, `sat_i8_add_k8`, `sat_i8_sub_k8`, `sat_i8_add_k9`, `sat_i8_sub_k9`, `sat_i8_add_k10`, `sat_i8_sub_k10`, `sat_i8_add_k11`, `sat_i8_sub_k11`, `sat_i8_add_k12`, `sat_i8_sub_k12`, `sat_i8_add_k13`, `sat_i8_sub_k13`, `sat_i8_add_k14`, `sat_i8_sub_k14`, `sat_i8_add_k15`, `sat_i8_sub_k15`, `sat_i8_add_k16`, `sat_i8_sub_k16`, `sat_i8_add_k17`, `sat_i8_sub_k17`, `sat_i8_add_k18`, `sat_i8_sub_k18`, `sat_i8_add_k19`, `sat_i8_sub_k19`, `sat_i8_add_k20`, `sat_i8_sub_k20` … *and 3032 more*

### blend (16384)

`blend_u8_k1`, `blend_u8_k2`, `blend_u8_k3`, `blend_u8_k4`, `blend_u8_k5`, `blend_u8_k6`, `blend_u8_k7`, `blend_u8_k8`, `blend_u8_k9`, `blend_u8_k10`, `blend_u8_k11`, `blend_u8_k12`, `blend_u8_k13`, `blend_u8_k14`, `blend_u8_k15`, `blend_u8_k16`, `blend_u8_k17`, `blend_u8_k18`, `blend_u8_k19`, `blend_u8_k20`, `blend_u8_k21`, `blend_u8_k22`, `blend_u8_k23`, `blend_u8_k24`, `blend_u8_k25`, `blend_u8_k26`, `blend_u8_k27`, `blend_u8_k28`, `blend_u8_k29`, `blend_u8_k30`, `blend_u8_k31`, `blend_u8_k32`, `blend_u8_k33`, `blend_u8_k34`, `blend_u8_k35`, `blend_u8_k36`, `blend_u8_k37`, `blend_u8_k38`, `blend_u8_k39`, `blend_u8_k40` … *and 16344 more*

### affine (16384)

`affine_u8_k1`, `affine_u8_k2`, `affine_u8_k3`, `affine_u8_k4`, `affine_u8_k5`, `affine_u8_k6`, `affine_u8_k7`, `affine_u8_k8`, `affine_u8_k9`, `affine_u8_k10`, `affine_u8_k11`, `affine_u8_k12`, `affine_u8_k13`, `affine_u8_k14`, `affine_u8_k15`, `affine_u8_k16`, `affine_u8_k17`, `affine_u8_k18`, `affine_u8_k19`, `affine_u8_k20`, `affine_u8_k21`, `affine_u8_k22`, `affine_u8_k23`, `affine_u8_k24`, `affine_u8_k25`, `affine_u8_k26`, `affine_u8_k27`, `affine_u8_k28`, `affine_u8_k29`, `affine_u8_k30`, `affine_u8_k31`, `affine_u8_k32`, `affine_u8_k33`, `affine_u8_k34`, `affine_u8_k35`, `affine_u8_k36`, `affine_u8_k37`, `affine_u8_k38`, `affine_u8_k39`, `affine_u8_k40` … *and 16344 more*

### poly (16384)

`poly2_u32_k1`, `poly2_u32_k2`, `poly2_u32_k3`, `poly2_u32_k4`, `poly2_u32_k5`, `poly2_u32_k6`, `poly2_u32_k7`, `poly2_u32_k8`, `poly2_u32_k9`, `poly2_u32_k10`, `poly2_u32_k11`, `poly2_u32_k12`, `poly2_u32_k13`, `poly2_u32_k14`, `poly2_u32_k15`, `poly2_u32_k16`, `poly2_u32_k17`, `poly2_u32_k18`, `poly2_u32_k19`, `poly2_u32_k20`, `poly2_u32_k21`, `poly2_u32_k22`, `poly2_u32_k23`, `poly2_u32_k24`, `poly2_u32_k25`, `poly2_u32_k26`, `poly2_u32_k27`, `poly2_u32_k28`, `poly2_u32_k29`, `poly2_u32_k30`, `poly2_u32_k31`, `poly2_u32_k32`, `poly2_u32_k33`, `poly2_u32_k34`, `poly2_u32_k35`, `poly2_u32_k36`, `poly2_u32_k37`, `poly2_u32_k38`, `poly2_u32_k39`, `poly2_u32_k40` … *and 16344 more*

### scaleq (7808)

`scaleq_u32_3_s8`, `scaleq_u32_3_s9`, `scaleq_u32_3_s10`, `scaleq_u32_3_s11`, `scaleq_u32_3_s12`, `scaleq_u32_3_s13`, `scaleq_u32_3_s14`, `scaleq_u32_3_s15`, `scaleq_u32_3_s16`, `scaleq_u32_3_s17`, `scaleq_u32_3_s18`, `scaleq_u32_3_s19`, `scaleq_u32_3_s20`, `scaleq_u32_3_s21`, `scaleq_u32_3_s22`, `scaleq_u32_3_s23`, `scaleq_u32_5_s8`, `scaleq_u32_5_s9`, `scaleq_u32_5_s10`, `scaleq_u32_5_s11`, `scaleq_u32_5_s12`, `scaleq_u32_5_s13`, `scaleq_u32_5_s14`, `scaleq_u32_5_s15`, `scaleq_u32_5_s16`, `scaleq_u32_5_s17`, `scaleq_u32_5_s18`, `scaleq_u32_5_s19`, `scaleq_u32_5_s20`, `scaleq_u32_5_s21`, `scaleq_u32_5_s22`, `scaleq_u32_5_s23`, `scaleq_u32_7_s8`, `scaleq_u32_7_s9`, `scaleq_u32_7_s10`, `scaleq_u32_7_s11`, `scaleq_u32_7_s12`, `scaleq_u32_7_s13`, `scaleq_u32_7_s14`, `scaleq_u32_7_s15` … *and 7768 more*

### wrap (16384)

`wrap_u8_mod1`, `wrap_u8_mod2`, `wrap_u8_mod3`, `wrap_u8_mod4`, `wrap_u8_mod5`, `wrap_u8_mod6`, `wrap_u8_mod7`, `wrap_u8_mod8`, `wrap_u8_mod9`, `wrap_u8_mod10`, `wrap_u8_mod11`, `wrap_u8_mod12`, `wrap_u8_mod13`, `wrap_u8_mod14`, `wrap_u8_mod15`, `wrap_u8_mod16`, `wrap_u8_mod17`, `wrap_u8_mod18`, `wrap_u8_mod19`, `wrap_u8_mod20`, `wrap_u8_mod21`, `wrap_u8_mod22`, `wrap_u8_mod23`, `wrap_u8_mod24`, `wrap_u8_mod25`, `wrap_u8_mod26`, `wrap_u8_mod27`, `wrap_u8_mod28`, `wrap_u8_mod29`, `wrap_u8_mod30`, `wrap_u8_mod31`, `wrap_u8_mod32`, `wrap_u8_mod33`, `wrap_u8_mod34`, `wrap_u8_mod35`, `wrap_u8_mod36`, `wrap_u8_mod37`, `wrap_u8_mod38`, `wrap_u8_mod39`, `wrap_u8_mod40` … *and 16344 more*

### satmul (8192)

`satmul_u8_k1`, `satmul_u8_k2`, `satmul_u8_k3`, `satmul_u8_k4`, `satmul_u8_k5`, `satmul_u8_k6`, `satmul_u8_k7`, `satmul_u8_k8`, `satmul_u8_k9`, `satmul_u8_k10`, `satmul_u8_k11`, `satmul_u8_k12`, `satmul_u8_k13`, `satmul_u8_k14`, `satmul_u8_k15`, `satmul_u8_k16`, `satmul_u8_k17`, `satmul_u8_k18`, `satmul_u8_k19`, `satmul_u8_k20`, `satmul_u8_k21`, `satmul_u8_k22`, `satmul_u8_k23`, `satmul_u8_k24`, `satmul_u8_k25`, `satmul_u8_k26`, `satmul_u8_k27`, `satmul_u8_k28`, `satmul_u8_k29`, `satmul_u8_k30`, `satmul_u8_k31`, `satmul_u8_k32`, `satmul_u8_k33`, `satmul_u8_k34`, `satmul_u8_k35`, `satmul_u8_k36`, `satmul_u8_k37`, `satmul_u8_k38`, `satmul_u8_k39`, `satmul_u8_k40` … *and 8152 more*

### thresh (8192)

`thresh_u32_k1`, `thresh_u32_k2`, `thresh_u32_k3`, `thresh_u32_k4`, `thresh_u32_k5`, `thresh_u32_k6`, `thresh_u32_k7`, `thresh_u32_k8`, `thresh_u32_k9`, `thresh_u32_k10`, `thresh_u32_k11`, `thresh_u32_k12`, `thresh_u32_k13`, `thresh_u32_k14`, `thresh_u32_k15`, `thresh_u32_k16`, `thresh_u32_k17`, `thresh_u32_k18`, `thresh_u32_k19`, `thresh_u32_k20`, `thresh_u32_k21`, `thresh_u32_k22`, `thresh_u32_k23`, `thresh_u32_k24`, `thresh_u32_k25`, `thresh_u32_k26`, `thresh_u32_k27`, `thresh_u32_k28`, `thresh_u32_k29`, `thresh_u32_k30`, `thresh_u32_k31`, `thresh_u32_k32`, `thresh_u32_k33`, `thresh_u32_k34`, `thresh_u32_k35`, `thresh_u32_k36`, `thresh_u32_k37`, `thresh_u32_k38`, `thresh_u32_k39`, `thresh_u32_k40` … *and 8152 more*

### ema (4096)

`ema_u32_a1`, `ema_u32_a2`, `ema_u32_a3`, `ema_u32_a4`, `ema_u32_a5`, `ema_u32_a6`, `ema_u32_a7`, `ema_u32_a8`, `ema_u32_a9`, `ema_u32_a10`, `ema_u32_a11`, `ema_u32_a12`, `ema_u32_a13`, `ema_u32_a14`, `ema_u32_a15`, `ema_u32_a16`, `ema_u32_a17`, `ema_u32_a18`, `ema_u32_a19`, `ema_u32_a20`, `ema_u32_a21`, `ema_u32_a22`, `ema_u32_a23`, `ema_u32_a24`, `ema_u32_a25`, `ema_u32_a26`, `ema_u32_a27`, `ema_u32_a28`, `ema_u32_a29`, `ema_u32_a30`, `ema_u32_a31`, `ema_u32_a32`, `ema_u32_a33`, `ema_u32_a34`, `ema_u32_a35`, `ema_u32_a36`, `ema_u32_a37`, `ema_u32_a38`, `ema_u32_a39`, `ema_u32_a40` … *and 4056 more*

### paritymask (1024)

`paritymask_u8_m1`, `paritymask_u8_m2`, `paritymask_u8_m3`, `paritymask_u8_m4`, `paritymask_u8_m5`, `paritymask_u8_m6`, `paritymask_u8_m7`, `paritymask_u8_m8`, `paritymask_u8_m9`, `paritymask_u8_m10`, `paritymask_u8_m11`, `paritymask_u8_m12`, `paritymask_u8_m13`, `paritymask_u8_m14`, `paritymask_u8_m15`, `paritymask_u8_m16`, `paritymask_u8_m17`, `paritymask_u8_m18`, `paritymask_u8_m19`, `paritymask_u8_m20`, `paritymask_u8_m21`, `paritymask_u8_m22`, `paritymask_u8_m23`, `paritymask_u8_m24`, `paritymask_u8_m25`, `paritymask_u8_m26`, `paritymask_u8_m27`, `paritymask_u8_m28`, `paritymask_u8_m29`, `paritymask_u8_m30`, `paritymask_u8_m31`, `paritymask_u8_m32`, `paritymask_u8_m33`, `paritymask_u8_m34`, `paritymask_u8_m35`, `paritymask_u8_m36`, `paritymask_u8_m37`, `paritymask_u8_m38`, `paritymask_u8_m39`, `paritymask_u8_m40` … *and 984 more*

### revb (48)

`revb_u16_s0`, `revb_u16_s2`, `revb_u16_s4`, `revb_u16_s6`, `revb_u16_s8`, `revb_u16_s10`, `revb_u16_s12`, `revb_u16_s14`, `revb_u16_s16`, `revb_u16_s18`, `revb_u16_s20`, `revb_u16_s22`, `revb_u16_s24`, `revb_u16_s26`, `revb_u16_s28`, `revb_u16_s30`, `revb_u32_s0`, `revb_u32_s2`, `revb_u32_s4`, `revb_u32_s6`, `revb_u32_s8`, `revb_u32_s10`, `revb_u32_s12`, `revb_u32_s14`, `revb_u32_s16`, `revb_u32_s18`, `revb_u32_s20`, `revb_u32_s22`, `revb_u32_s24`, `revb_u32_s26`, `revb_u32_s28`, `revb_u32_s30`, `revb_u64_s0`, `revb_u64_s2`, `revb_u64_s4`, `revb_u64_s6`, `revb_u64_s8`, `revb_u64_s10`, `revb_u64_s12`, `revb_u64_s14` … *and 8 more*

### gray (256)

`gray8_0`, `gray8_1`, `gray8_2`, `gray8_3`, `gray8_4`, `gray8_5`, `gray8_6`, `gray8_7`, `gray8_8`, `gray8_9`, `gray8_10`, `gray8_11`, `gray8_12`, `gray8_13`, `gray8_14`, `gray8_15`, `gray8_16`, `gray8_17`, `gray8_18`, `gray8_19`, `gray8_20`, `gray8_21`, `gray8_22`, `gray8_23`, `gray8_24`, `gray8_25`, `gray8_26`, `gray8_27`, `gray8_28`, `gray8_29`, `gray8_30`, `gray8_31`, `gray8_32`, `gray8_33`, `gray8_34`, `gray8_35`, `gray8_36`, `gray8_37`, `gray8_38`, `gray8_39` … *and 216 more*

### dot (1024)

`dot_u8_len2`, `dot_u8_len3`, `dot_u8_len4`, `dot_u8_len5`, `dot_u8_len6`, `dot_u8_len7`, `dot_u8_len8`, `dot_u8_len9`, `dot_u8_len10`, `dot_u8_len11`, `dot_u8_len12`, `dot_u8_len13`, `dot_u8_len14`, `dot_u8_len15`, `dot_u8_len16`, `dot_u8_len17`, `dot_u8_len18`, `dot_u8_len19`, `dot_u8_len20`, `dot_u8_len21`, `dot_u8_len22`, `dot_u8_len23`, `dot_u8_len24`, `dot_u8_len25`, `dot_u8_len26`, `dot_u8_len27`, `dot_u8_len28`, `dot_u8_len29`, `dot_u8_len30`, `dot_u8_len31`, `dot_u8_len32`, `dot_u8_len33`, `dot_u8_len34`, `dot_u8_len35`, `dot_u8_len36`, `dot_u8_len37`, `dot_u8_len38`, `dot_u8_len39`, `dot_u8_len40`, `dot_u8_len41` … *and 984 more*

### fir (256)

`fir_u32_taps2`, `fir_u32_taps3`, `fir_u32_taps4`, `fir_u32_taps5`, `fir_u32_taps6`, `fir_u32_taps7`, `fir_u32_taps8`, `fir_u32_taps9`, `fir_u32_taps10`, `fir_u32_taps11`, `fir_u32_taps12`, `fir_u32_taps13`, `fir_u32_taps14`, `fir_u32_taps15`, `fir_u32_taps16`, `fir_u32_taps17`, `fir_u32_taps18`, `fir_u32_taps19`, `fir_u32_taps20`, `fir_u32_taps21`, `fir_u32_taps22`, `fir_u32_taps23`, `fir_u32_taps24`, `fir_u32_taps25`, `fir_u32_taps26`, `fir_u32_taps27`, `fir_u32_taps28`, `fir_u32_taps29`, `fir_u32_taps30`, `fir_u32_taps31`, `fir_u32_taps32`, `fir_u32_taps33`, `fir_u32_taps34`, `fir_u32_taps35`, `fir_u32_taps36`, `fir_u32_taps37`, `fir_u32_taps38`, `fir_u32_taps39`, `fir_u32_taps40`, `fir_u32_taps41` … *and 216 more*

### bn_add_limbs (256)

`bn_add_limbs1`, `bn_add_limbs2`, `bn_add_limbs3`, `bn_add_limbs4`, `bn_add_limbs5`, `bn_add_limbs6`, `bn_add_limbs7`, `bn_add_limbs8`, `bn_add_limbs9`, `bn_add_limbs10`, `bn_add_limbs11`, `bn_add_limbs12`, `bn_add_limbs13`, `bn_add_limbs14`, `bn_add_limbs15`, `bn_add_limbs16`, `bn_add_limbs17`, `bn_add_limbs18`, `bn_add_limbs19`, `bn_add_limbs20`, `bn_add_limbs21`, `bn_add_limbs22`, `bn_add_limbs23`, `bn_add_limbs24`, `bn_add_limbs25`, `bn_add_limbs26`, `bn_add_limbs27`, `bn_add_limbs28`, `bn_add_limbs29`, `bn_add_limbs30`, `bn_add_limbs31`, `bn_add_limbs32`, `bn_add_limbs33`, `bn_add_limbs34`, `bn_add_limbs35`, `bn_add_limbs36`, `bn_add_limbs37`, `bn_add_limbs38`, `bn_add_limbs39`, `bn_add_limbs40` … *and 216 more*

### bn_sub_limbs (256)

`bn_sub_limbs1`, `bn_sub_limbs2`, `bn_sub_limbs3`, `bn_sub_limbs4`, `bn_sub_limbs5`, `bn_sub_limbs6`, `bn_sub_limbs7`, `bn_sub_limbs8`, `bn_sub_limbs9`, `bn_sub_limbs10`, `bn_sub_limbs11`, `bn_sub_limbs12`, `bn_sub_limbs13`, `bn_sub_limbs14`, `bn_sub_limbs15`, `bn_sub_limbs16`, `bn_sub_limbs17`, `bn_sub_limbs18`, `bn_sub_limbs19`, `bn_sub_limbs20`, `bn_sub_limbs21`, `bn_sub_limbs22`, `bn_sub_limbs23`, `bn_sub_limbs24`, `bn_sub_limbs25`, `bn_sub_limbs26`, `bn_sub_limbs27`, `bn_sub_limbs28`, `bn_sub_limbs29`, `bn_sub_limbs30`, `bn_sub_limbs31`, `bn_sub_limbs32`, `bn_sub_limbs33`, `bn_sub_limbs34`, `bn_sub_limbs35`, `bn_sub_limbs36`, `bn_sub_limbs37`, `bn_sub_limbs38`, `bn_sub_limbs39`, `bn_sub_limbs40` … *and 216 more*

### bn_or_limbs (256)

`bn_or_limbs1`, `bn_or_limbs2`, `bn_or_limbs3`, `bn_or_limbs4`, `bn_or_limbs5`, `bn_or_limbs6`, `bn_or_limbs7`, `bn_or_limbs8`, `bn_or_limbs9`, `bn_or_limbs10`, `bn_or_limbs11`, `bn_or_limbs12`, `bn_or_limbs13`, `bn_or_limbs14`, `bn_or_limbs15`, `bn_or_limbs16`, `bn_or_limbs17`, `bn_or_limbs18`, `bn_or_limbs19`, `bn_or_limbs20`, `bn_or_limbs21`, `bn_or_limbs22`, `bn_or_limbs23`, `bn_or_limbs24`, `bn_or_limbs25`, `bn_or_limbs26`, `bn_or_limbs27`, `bn_or_limbs28`, `bn_or_limbs29`, `bn_or_limbs30`, `bn_or_limbs31`, `bn_or_limbs32`, `bn_or_limbs33`, `bn_or_limbs34`, `bn_or_limbs35`, `bn_or_limbs36`, `bn_or_limbs37`, `bn_or_limbs38`, `bn_or_limbs39`, `bn_or_limbs40` … *and 216 more*

### bn_xor_limbs (256)

`bn_xor_limbs1`, `bn_xor_limbs2`, `bn_xor_limbs3`, `bn_xor_limbs4`, `bn_xor_limbs5`, `bn_xor_limbs6`, `bn_xor_limbs7`, `bn_xor_limbs8`, `bn_xor_limbs9`, `bn_xor_limbs10`, `bn_xor_limbs11`, `bn_xor_limbs12`, `bn_xor_limbs13`, `bn_xor_limbs14`, `bn_xor_limbs15`, `bn_xor_limbs16`, `bn_xor_limbs17`, `bn_xor_limbs18`, `bn_xor_limbs19`, `bn_xor_limbs20`, `bn_xor_limbs21`, `bn_xor_limbs22`, `bn_xor_limbs23`, `bn_xor_limbs24`, `bn_xor_limbs25`, `bn_xor_limbs26`, `bn_xor_limbs27`, `bn_xor_limbs28`, `bn_xor_limbs29`, `bn_xor_limbs30`, `bn_xor_limbs31`, `bn_xor_limbs32`, `bn_xor_limbs33`, `bn_xor_limbs34`, `bn_xor_limbs35`, `bn_xor_limbs36`, `bn_xor_limbs37`, `bn_xor_limbs38`, `bn_xor_limbs39`, `bn_xor_limbs40` … *and 216 more*

### mask (248)

`mask_u8_b1`, `mask_u8_b2`, `mask_u8_b3`, `mask_u8_b4`, `mask_u8_b5`, `mask_u8_b6`, `mask_u8_b7`, `mask_u8_b8`, `mask_u8_b9`, `mask_u8_b10`, `mask_u8_b11`, `mask_u8_b12`, `mask_u8_b13`, `mask_u8_b14`, `mask_u8_b15`, `mask_u8_b16`, `mask_u8_b17`, `mask_u8_b18`, `mask_u8_b19`, `mask_u8_b20`, `mask_u8_b21`, `mask_u8_b22`, `mask_u8_b23`, `mask_u8_b24`, `mask_u8_b25`, `mask_u8_b26`, `mask_u8_b27`, `mask_u8_b28`, `mask_u8_b29`, `mask_u8_b30`, `mask_u8_b31`, `mask_u8_b32`, `mask_u8_b33`, `mask_u8_b34`, `mask_u8_b35`, `mask_u8_b36`, `mask_u8_b37`, `mask_u8_b38`, `mask_u8_b39`, `mask_u8_b40` … *and 208 more*

### unit_conv_ (512)

`unit_conv_1`, `unit_conv_2`, `unit_conv_3`, `unit_conv_4`, `unit_conv_5`, `unit_conv_6`, `unit_conv_7`, `unit_conv_8`, `unit_conv_9`, `unit_conv_10`, `unit_conv_11`, `unit_conv_12`, `unit_conv_13`, `unit_conv_14`, `unit_conv_15`, `unit_conv_16`, `unit_conv_17`, `unit_conv_18`, `unit_conv_19`, `unit_conv_20`, `unit_conv_21`, `unit_conv_22`, `unit_conv_23`, `unit_conv_24`, `unit_conv_25`, `unit_conv_26`, `unit_conv_27`, `unit_conv_28`, `unit_conv_29`, `unit_conv_30`, `unit_conv_31`, `unit_conv_32`, `unit_conv_33`, `unit_conv_34`, `unit_conv_35`, `unit_conv_36`, `unit_conv_37`, `unit_conv_38`, `unit_conv_39`, `unit_conv_40` … *and 472 more*

### geo_scale_ (1024)

`geo_scale_1`, `geo_scale_2`, `geo_scale_3`, `geo_scale_4`, `geo_scale_5`, `geo_scale_6`, `geo_scale_7`, `geo_scale_8`, `geo_scale_9`, `geo_scale_10`, `geo_scale_11`, `geo_scale_12`, `geo_scale_13`, `geo_scale_14`, `geo_scale_15`, `geo_scale_16`, `geo_scale_17`, `geo_scale_18`, `geo_scale_19`, `geo_scale_20`, `geo_scale_21`, `geo_scale_22`, `geo_scale_23`, `geo_scale_24`, `geo_scale_25`, `geo_scale_26`, `geo_scale_27`, `geo_scale_28`, `geo_scale_29`, `geo_scale_30`, `geo_scale_31`, `geo_scale_32`, `geo_scale_33`, `geo_scale_34`, `geo_scale_35`, `geo_scale_36`, `geo_scale_37`, `geo_scale_38`, `geo_scale_39`, `geo_scale_40` … *and 984 more*

### rangefold (8190)

`rangefold_u8_k1`, `rangefold_u8_k2`, `rangefold_u8_k3`, `rangefold_u8_k4`, `rangefold_u8_k5`, `rangefold_u8_k6`, `rangefold_u8_k7`, `rangefold_u8_k8`, `rangefold_u8_k9`, `rangefold_u8_k10`, `rangefold_u8_k11`, `rangefold_u8_k12`, `rangefold_u8_k13`, `rangefold_u8_k14`, `rangefold_u8_k15`, `rangefold_u8_k16`, `rangefold_u8_k17`, `rangefold_u8_k18`, `rangefold_u8_k19`, `rangefold_u8_k20`, `rangefold_u8_k21`, `rangefold_u8_k22`, `rangefold_u8_k23`, `rangefold_u8_k24`, `rangefold_u8_k25`, `rangefold_u8_k26`, `rangefold_u8_k27`, `rangefold_u8_k28`, `rangefold_u8_k29`, `rangefold_u8_k30`, `rangefold_u8_k31`, `rangefold_u8_k32`, `rangefold_u8_k33`, `rangefold_u8_k34`, `rangefold_u8_k35`, `rangefold_u8_k36`, `rangefold_u8_k37`, `rangefold_u8_k38`, `rangefold_u8_k39`, `rangefold_u8_k40` … *and 8150 more*

---

Hand written core (`lib/core.ab`): `putc newline print println print_int print_hex min3 max3 clamp is_prime ipow zero mem_copy mem_equal swap64 sort_i64 array_sum strlen_local rand_seed rand_range exit`.
