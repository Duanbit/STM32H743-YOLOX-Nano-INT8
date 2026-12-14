# Projects

本目录保存 Keil MDK 工程文件。

## 打开工程

```text
Projects/MDK-ARM/STM32H743.uvprojx
```

## 构建环境

| 项目 | 配置 |
|---|---|
| IDE | Keil MDK 5.x |
| Compiler | ARM Compiler 6.24（AC6） |
| Device | STM32H743VITx |
| Target | DCMI |
| Flash | 2 MB，起始地址 `0x08000000` |

## 构建步骤

1. 打开 `STM32H743.uvprojx`；
2. 选择 ARM Compiler 6.24；
3. 执行 `Project -> Rebuild all target files`；
4. 烧录生成的 HEX/AXF，或使用 `releases/` 中已归档固件。

## 输出文件

Keil 默认输出到：

```text
Output/STM32H743.axf
Output/STM32H743.hex
```

`Output/` 是编译产物，不提交到 Git，可通过重新构建生成。发布固件统一放在根目录 `releases/` 下。
