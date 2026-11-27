**注意：本程序完全由GPT Vibe Coding生成，没有人类在代码层面给予过任何形式的干预，属于纯粹的许愿式作品。除本段外的README.md也完全由GPT生成。本人不对代码对计算器造成的后果承担任何责任，使用者应当在清晰了解该程序可能造成的风险后酌情使用。本程序仅针对fx-CG100 OS 2.00版本，且无法在任何其它型号固件（如fx-CG50）及版本（如任何高于2.00版本的fx-CG100固件）上运行。**

**Notice: This program was created entirely through GPT vibe coding, with no human intervention of any kind at the code level. It is purely a wish-driven project. Apart from the Chinese notice above, this README.md was also generated entirely by GPT. I accept no responsibility for any consequences this code may have for your calculator. Users should understand the possible risks and exercise their own judgment before using it. This program targets fx-CG100 OS 2.00 exclusively and cannot run on firmware for any other model (such as fx-CG50) or any other version (including fx-CG100 firmware later than 2.00).**

# Program100

Program100 是面向 CASIO fx-CG100 **OS 2.00 + MPM** 的 BASIC 程序管理与编辑应用，通过系统中的 CASIO BASIC 解释器运行程序。

支持程序创建、编辑、改名、复制、密码和搜索，原生 TXT 导入导出，以及数值、图形、矩阵、向量、List、数表和动态图结果。原有功能键操作集中在 **TOOLS** 菜单；Catalog 支持功能分类和 All 首字母导航。

`Menu` 命令使用系统原生选项菜单，支持二至九项、数字快捷选择及标签跳转。BACK 和 AC 均中止当前程序。

## 构建

需要：

- 支持 SH4、大端和 Hitachi ABI 的 GCC/binutils，默认命令前缀为 `sh-elf-`。
- `fxgxa`，用于生成 G3A 文件。
- Python 3.9 或更新版本，仅使用标准库。

在项目根目录执行：

```sh
sh build.sh
```

使用其他命令前缀或工具路径时：

```sh
CROSS_COMPILE=sh3eb-elf- PYTHON=python3 FXGXA=/path/to/fxgxa sh build.sh
```

构建会生成接口头和 stub，编译 `libprogram100.a`，链接应用，封装图标，最后检查链接后的 stub 指令与目标地址。产物统一位于 `build/`：

- `Program100.g3a`：应用安装文件。
- `libprogram100.a`：具名系统入口的静态 stub 库。
- ELF、映射、符号、反汇编及 ABI 检查结果：供调试使用。

构建不需要固件镜像、模拟器或网络连接。通过 MPM 的正常安装方式使用生成的 G3A。

## 工程结构

| 目录或文件 | 内容 |
| --- | --- |
| `src/` | 应用、编辑器、存储和结果控制器 |
| `sdk/include/cw/program_api.h` | 具名系统接口声明 |
| `sdk/api.json` | 系统入口的名称、调用签名和运行时偏移 |
| `sdk/src/` | SH 尾跳 stub 和动态入口绑定源码 |
| `sdk/API.md` | 系统入口清单 |
| `assets/` | 启动器图标 |
| `tools/` | 接口生成、G3A 封装和静态 ABI 检查 |
| `link.ld` | G3A 代码、数据和栈的链接布局 |

## 系统接口

应用通过自编头文件和静态 stub 库调用系统函数：

```c
#include "cw/program_api.h"

int angle = CW_GetSetupSetting(0x13);
CW_SetSetupSetting(0x13, angle);
CW_Bdisp_PutDisp_DD();
```

接口名称采用社区命名和描述性命名。原地入口由 stub 尾跳到 ROM；需要搬移的入口在运行时完成复制、重定位和缓存同步后统一绑定。stub 不修改栈指针、返回地址或参数寄存器，保留第五个及后续栈参数的位置。

支持范围是 OS 2.00。运行时检查实际需要复制的代码和数据片段，再使用 MPM 提供的可用内存范围建立图形缓冲区与执行区。内存保护、原生对象布局检查和退出清理保留在应用中。

菜单使用的内容区备份与图形缓冲区一起从 MPM 可用区域预留，应用运行期间共用，不使用系统堆或栈存放这块图像。

Catalog 从设备固件生成，并缓存到存储空间中的 `PRGMCAT.dat`；词条显示使用系统 token 名称。缓存失效或不存在时会重新生成。

从 Python 返回后，如果启动时提示 `Memory unavailable`，请先打开内置 Calculate 应用，再重新启动 Program100。

## 来源与许可

系统接口、兼容性行为及资源来源见 [NOTICES.md](NOTICES.md)。本工程采用 [MIT 许可证](LICENSE)。
