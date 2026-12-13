# ABYSS 2.0 改了什么

## 一、库：113,356 → 220,765 个函数

新增 `tools/genlib2.py`，18 个参数化族，共 **107,430** 个函数。每个函数都是独立函数体，
参数（常量、位移、类型宽度）直接编进指令流，不是别名。

主要几族：

- `mix2_*` 16,384 条　两段 shift/multiply 混淆，常量烘死
- `affine_*` 16,384 条　`x*a + b`，a、b 都烘死
- `poly2_*` 16,384 条　`a*x*x + b`
- `wrap_*` 16,384 条　按烘死的模数取余
- `rangefold_*` 8,190 条　把值折进 `[N, 3N]`
- `satmul_*` 8,192 条　先乘再饱和，永不回绕
- `thresh_*` 8,192 条　无分支 `x >= N`
- `scaleq_*` 7,808 条　乘 `n / 2^s`，用移位实现
- `ema_*` 4,096 条　指数滑动平均，alpha 烘死
- `dot_*` / `bn_*` / `geo_scale_*` / `paritymask_*` 各 1,024 条
- `unit_conv_*` 512、`fir_*` 256、`gray8_*` 256、`mask_*` 248、`revb_*` 48

## 二、指令集：183 → 194 条，多出一层"机器层"

原来的指令集管数据，不管机器。这次加了 11 条，直接摸到机器本体：

| 指令 | 写法 | 作用 |
|---|---|---|
| `mrd` | `mrd r0, 1` | 读机器寄存器：pc、sp、fp、flags、heap、heap_end、memsz、steps、rng、page、exitcode、段基址 |
| `mwr` | `mwr r0, 1` | 写机器寄存器（pc/sp/fp/flags/heap/heap_end 可写，其余陷阱 13） |
| `prot` | `prot r0, r1, 5` | 页级权限：1 读、2 写、4 执行，按 4 KiB 页生效 |
| `isr` | `isr r0, r1` | 给 0..15 号中断向量装处理函数 |
| `int` | `int r0` | 触发中断：压 flags、压 pc、跳转 |
| `iret` | `iret` | 中断返回：弹 pc、弹 flags |
| `svc` | `svc` | 裸系统调用，号在 r0，参数 r1..r3 |
| `cpuid` | `cpuid r0, 5` | 机器描述，含特性位 |
| `rdtsc` | `rdtsc r0` | 已执行指令数（确定值，不是墙上时间） |
| `brk` | `brk r0` | 移动堆顶，返回旧值（0 = 查询） |
| `isync` | `isync` | 取指屏障 |

配套的三件事：

- 新陷阱码：**12** 权限违规、**13** 机器寄存器只读、**14** 无处理函数的中断
- 新系统调用：**16** `brk`、**17** `mprotect`、**18** `ticks`、**19** `cpuid`
- 新汇编指令：`.insn mrd, r0, 0, 1` —— 直接吐一个 8 字节的指令字

页权限只拦取指、load 系列、store 系列、push/pop。整块操作（memcpy、memset、
strcpy 那批）在页表之前就存在，没有拦，这一点文档里写明了。没用过 `prot` 的程序
不分配页表，零开销。

## 三、怎么编

```sh
./build.sh              # 全量库，几分钟
LIB_LEAN=1 ./build.sh   # 只编第一代（113k），快
LIB_TARGET=20000 ./build.sh   # 只要前 2 万条新族
```

`build.sh` 现在会先跑 `tools/validate_ab.py` 做静态检查（每条指令的助记符、
操作数形态、寄存器范围、32 位立即数、分支目标是否解析），再交给汇编器。

## 四、验证到什么程度（说实话）

- C 工具链：只做了编译（gcc，`-Wall -Wextra` 无新增告警），**没有在本机运行**。
- 生成的 22 万函数：全部通过 `tools/validate_ab.py` 静态校验（零错误），
  **没有在本机汇编成 .abi**，所以 `build/libabyss.abi` 需要你在自己机器上跑一次 `build.sh` 生成。
- `tests/machine.ab` 与 `examples/machine.ab` 是我手写的，静态校验通过，同样没有实跑。
  装好之后先跑 `sh tests/run.sh`，machine 这条要是没过，把输出发我。
