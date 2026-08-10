# macos-regedit

> **原作者**：[heyManNice](https://github.com/heyManNice) · **原项目**：[heyManNice/regedit](https://github.com/heyManNice/regedit)（Linux 版 regedit，GPLv3）
> 本项目是该项目的 **macOS 移植版**，继续遵循 **GPLv3** 开源协议（详见 [LICENSE](LICENSE)）。

> macOS 版 regedit —— 用 **C + Objective-C + GTK3**（原生 Quartz 后端）编写，在视觉与交互上模仿 Windows 注册表编辑器（`regedit.exe`）的**系统配置文件浏览器**；Objective-C 用于获取 macOS 原生系统资源（强调色、系统图标、原生菜单栏）。

本项目把 Windows `regedit` 的经典交互「左侧注册表树 + 右侧键值列表」映射到 macOS 世界：

| Windows 概念 | macOS 映射 |
| --- | --- |
| `HKEY_LOCAL_MACHINE`（系统级配置） | `/etc` |
| `HKEY_CURRENT_USER`（用户级配置） | `~/Library/Preferences` |
| `HKEY_SYSTEM_BOOT`（引导/系统偏好） | `/Library/Preferences`（macOS 无 `/boot`，故映射至此） |
| 注册表树（键/子键） | 文件系统目录树 |
| 注册表值（名称 / 类型 / 数据） | 解析后的每一条配置项 |
| 值类型（`REG_DWORD` / `REG_SZ` 等） | `Number` / `String` / `Boolean` |
| 值的启用/禁用 | 配置项是否被注释（`启用` 列） |
| — | 配置文件的注释以**备注**列展示 |

> macOS 上系统/应用偏好的主力载体是 **plist 属性列表**（XML 格式），它们会被识别为 XML 并以树形视图呈现——这正是「macOS 的注册表」。

---

## ✨ 特性

- 🗂️ **「计算机」根 + 三个根键**：`HKEY_LOCAL_MACHINE`(`/etc`)、`HKEY_CURRENT_USER`(`~/Library/Preferences`)、`HKEY_SYSTEM_BOOT`(`/Library/Preferences`)，左侧树懒加载展示目录结构，同级目录以虚线连接。
- 🔍 **基于内容嗅探的格式识别**：配置无法仅凭后缀判断，程序读取文件内容猜测格式——`JSON → XML → INI 节 → key=value → 关键字-参数 → 未知`；`{` 开头判定为 JSON，`[` 开头需验证为合法 JSON 数组（否则按 INI 节处理）。
- 🧮 **智能类型识别**：自动区分配置值的类型——
  - `Number`（整数 / 浮点 / 十六进制，类比 `REG_DWORD`）
  - `String`（类比 `REG_SZ`）
  - `Boolean`（`true/false`、`yes/no`、`0/1`）
- ✅ **启用列**：最前显示 `true`/`false`。被注释的配置（如 `#Port 22`）识别为未启用，说明文字注释自动忽略。
- 💬 **备注列**：每个配置项显示**上方最近的一条注释**，一条注释可说明其下方多个配置项。
- 📖 **man 说明面板**：选中配置项时，底部面板查询 `man 5 <配置文件>` 并只显示该配置项的说明段落（如 `man 5 ssh_config`）；未选中时面板自动隐藏。
- 🔷 **INI 节可展开**：带分节（`[xxx]`）的格式将每个节显示为可展开的父行（`[节名]`），点击展开/收起该节下的配置项；无节的格式（键值对等）保持平铺列表。
- 📝 **文本兜底**：不支持的格式、以及以 shebang（`#!`）开头的脚本，均以纯文本视图打开。
- ✏️ **编辑与写回**：直接在表格中修改「数据」列或切换「启用」列（被注释的配置去掉 `#` 即启用），通过 **编辑 → 保存修改**（`⌘S`）写回文件，保留原行的缩进、引号与行内注释。写入前自动备份原文件到**统一备份目录**（`~/Library/Application Support/macos-regedit/backups/` 下按原路径镜像），每个文件**保留最近 3 份**（`.bak` 最新 → `.bak.1` → `.bak.2` 最旧，数字轮转自动淘汰）。权限不足（如 `/etc` 下文件）时自动弹出 macOS 管理员授权对话框提权写入（仅限三个配置根目录内的普通文件）。
- 🎨 **色调跟随系统**：选中行、按钮、菜单高亮、勾选框、开关等主视觉元素的强调色**实时**跟随 macOS 系统强调色（系统设置中修改后即时生效，无需重启）。
- 🗂️ **macOS 原生图标**：左侧树使用与 Finder 一致的**系统原生图标**——蓝色文件夹、文档图标；「计算机」根节点按**本机硬件型号**显示对应机型图标（读 `hw.model` 从系统图标库 `CoreTypes.bundle` 匹配，如 MacBook Pro / Mac mini，未知机型回退通用电脑图标；`NSWorkspace`/`NSImage` 直接获取，Retina 清晰）。
- 🍎 **原生菜单栏**：macOS 系统菜单栏（屏幕顶部）提供 文件/编辑/查看/收藏夹/帮助 全部选项（含动态收藏夹列表），与应用内菜单栏共存，兼顾两种使用习惯。
- 🌲 **JSON / XML 树形视图**：JSON 内容（对象/数组/数字/字符串/布尔/空值类型区分，数组元素带 `[下标]` 索引）与 XML 内容（容器元素可展开，叶子元素为配置项，属性以 `@名` 展示）都以可展开的树形列表展示——**XML plist 即由此呈现**。
- 🚀 **命令行打开文件**：`macos-regedit /path/to/file` 启动后直接定位到该文件并展示（树中自动逐级展开选中）。
- 🧹 **目录树过滤**：大于 128KB 的文件、非文本（二进制）文件、空文件夹不在树中显示。
- 🖱️ **交互细节**：双击目录展开/收起；树节点右键菜单（展开/折叠、复制项名称等）；表格各列可拖拽调节宽度；地址栏实时显示当前路径并可输入路径跳转。
- 🎨 **regedit 风格界面**：五个菜单（文件 / 编辑 / 查看 / 收藏夹 / 帮助）、地址栏、左右分栏 + 底部说明面板。

---

## 🖥️ 界面布局

```
┌─────────────────────────────────────────────────────────────────┐
│ 文件  编辑  查看  收藏夹  帮助                                 │
├─────────────────────────────────────────────────────────────────┤
│ ┌─────────────────────────────────────────────────────────────┐ │
│ │ /Library/Preferences/（地址栏：显示/输入路径回车跳转）       │ │
│ └─────────────────────────────────────────────────────────────┘ │
├──────────────────────┬──────────────────────────────────────────┤
│  树视图（左侧）       │  配置项列表（右侧）                      │
│                      │  ┌──────┬───────────┬──────┬─────────┐ │
│  计算机              │  │ 启用 │ 名称      │ 类型 │  数据   │ │
│  ├─ HKEY_LOCAL_MACH  │  ├──────┼───────────┼──────┼─────────┤ │
│  │  └─ ssh_config    │  │ true │ Port      │Number│ 22      │ │
│  ├─ HKEY_CURRENT_USE │  │ false│ PermitR…  │String│ yes     │ │
│  ├─ HKEY_SYSTEM_BOOT │  └──────┴───────────┴──────┴─────────┘ │
│  └─ …                │  ────────────────────────────────────── │
│                      │  说明：Port（man 5 ssh_config）         │
│                      │  被选中的配置项的 man 说明段落 …        │
└──────────────────────┴──────────────────────────────────────────┘
```

> 未选中表格行时底部说明面板隐藏；选中后显示并查询 man。

---

## 📦 支持的配置文件格式

> 均为「一行一条配置」的风格，天然符合「每一行配置变成一个可视化选项」的设计；其余格式（含 shebang 脚本）以文本编辑器兜底展示。

| 格式 | 语法要点 | macOS 示例位置 |
| --- | --- | --- |
| **XML（含 plist）** | 嵌套元素树 + 属性；容器元素可展开，叶子元素为配置项，属性以 `@名` 展示 | `~/Library/Preferences/*.plist`（XML 格式的属性列表，系统与应用的「注册表」） |
| **JSON** | 以 `{` / `[` 开头；以可展开树形列表展示，不解析为配置行 | 应用导出的 JSON 配置文件 |
| **INI**（分节键值） | `[节]` + `key = value`；注释 `;` / `#` | `~/.config` 下的文本配置（存在时） |
| **扁平 KeyValue** | `key=value` / `key value`，无分节 | `/etc` 下的键值类文本 |
| **关键字-参数** | `关键字 参数`（空白/Tab 分隔） | `/etc/ssh/ssh_config` |

> JSON / XML 采用树形视图（对象/数组/标量类型区分），不属于「一行一条配置」的列表风格，因此不使用启用/备注列。

> 识别到 `#Port 22` 这类被注释的配置时，会以「未启用」项展示；说明文字（长句）注释忽略。

> 格式识别采用**注册表模式**：每种格式是一个 driver（嗅探器 + 解析器），按优先级排列，新增格式只需追加一个条目；检测与解析都基于**一次性读取**的文件内容，不重复读盘。

---

## 🧩 数据类型

| 配置文件中的写法 | 识别类型 | 显示 | regedit 类比 |
| --- | --- | --- | --- |
| `123`、`3.14`、`0x1F` | 数字 | `Number` | `REG_DWORD` / `REG_QWORD` |
| `"..."` 或普通文本 | 字符串 | `String` | `REG_SZ` |
| `true/false`、`yes/no`、`on/off`、`1/0` | 布尔值 | `Boolean` | `REG_DWORD (0/1)` |
| `# ...` / `; ...` | 注释 | 备注列 | 上方最近一条注释 |
| JSON / XML 值 | 对象 / 数组 / 数字 / 字符串 / 布尔 / 空 | `Object` / `Array` / `Number` / `String` / `Boolean` / `Null` | — |

---

## 🛠️ 构建与运行

### 依赖（Homebrew）

```bash
brew install gtk+3 json-glib meson ninja pkgconf
```

> GTK3 使用原生 Quartz 后端，无需 X11 / XQuartz。

### 编译

```bash
meson setup builddir
meson compile -C builddir
```

### 运行

```bash
./builddir/macos-regedit                # 浏览系统与用户配置文件
./builddir/macos-regedit 路径/文件       # 启动并直接打开指定文件
./builddir/macos-regedit testdata/sample.json  # 快速预览 JSON 树形展示
```

### 打包为 .app / .dmg（签名 + 公证）

```bash
./scripts/package-macos.sh              # 生成 macos-regedit.app 与 macos-regedit-v0.1.0-macos-arm64.dmg
open macos-regedit.app                  # 双击式启动
```

> 打包脚本生成标准 `.app` 包（Info.plist + 可执行文件 + 图标）与 `.dmg` 安装映像（内含 Applications 快捷方式），运行仍依赖 Homebrew 的 GTK3 运行时。无 Developer ID 证书时自动退回 ad-hoc 签名（本机可用，对外分发有 Gatekeeper 警告）。

**对外分发（签名 + 公证，消除 Gatekeeper 警告）**：

1. 在 Apple Developer 门户生成 **Developer ID Application** 证书并安装到钥匙串；
2. 一次性存储公证凭据（仅存本机钥匙串，不外泄密码）：

   ```bash
   xcrun notarytool store-credentials "AC_PASSWORD" \
       --apple-id 你的AppleID --team-id 你的TeamID \
       --password 你的App专用密码
   ```

3. 设置环境变量后重跑打包脚本，自动完成签名 + 公证 + 附加票据：

   ```bash
   NOTARY_PROFILE=AC_PASSWORD ./scripts/package-macos.sh
   ```

> 脚本自动从钥匙串查找 "Developer ID Application" 证书，以 **Hardened Runtime** 签名并注入 `scripts/macos-regedit.entitlements`（关闭库校验，兼容 Homebrew 的 ad-hoc 签名库）；也可用 `DEVELOPER_ID` 环境变量显式指定签名身份。

### 测试

```bash
meson test -C builddir
```

> 单元测试除临时构造的输入外，还会读取 `testdata/` 下每种格式的**真实示例文件**并逐项断言解析结果（格式识别、类型、注释、启用状态等），作为回归保护；这些示例也可直接用 `macos-regedit testdata/<文件>` 在界面中人工预览。

> ⚠️ 提示：`/etc` 下个别文件（如 `master.passwd`）需要 root 权限才能读取，此时可用 `sudo ./builddir/macos-regedit` 运行以获得完整目录树。

---

## 📁 项目结构

```
macos-regedit/
├── meson.build              # Meson 构建定义（含单元测试）
├── scripts/
│   ├── package-macos.sh           # 打包生成 .app 与 .dmg（Developer ID 签名 + 公证）
│   └── macos-regedit.entitlements # 签名 entitlements（Hardened Runtime）
├── icons/
│   └── AppIcon.icns         # 应用图标
├── src/
│   ├── main.c               # 程序入口
│   ├── app.c / app.h        # GTK 应用初始化与生命周期
│   ├── ui/
│   │   ├── main_window.c/h  # 主窗口：五个菜单 + 地址栏 + 左右分栏
│   │   ├── tree_pane.c/h    # 左侧文件树（计算机 + 三个根键，懒加载/右键/虚线）
│   │   ├── value_pane.c/h   # 右侧配置项表格 + 文本兜底 + man 说明面板（含结果缓存）
│   │   ├── window_state.c/h # 窗口几何与上次路径的会话状态保存/恢复
│   │   ├── accent.m/h       # 界面强调色实时跟随 macOS 系统主色调（GTK CSS）
│   │   ├── native.m/h       # macOS 原生图标（NSWorkspace/NSImage → GdkPixbuf，含本机机型图标）
│   │   └── menubar.m/h      # macOS 系统菜单栏（与应用内菜单共存）
│   ├── core/
│   │   ├── scanner.c/h      # 目录扫描（含超大/非文本/空目录过滤）
│   │   ├── roots.c/h        # 注册表根键 → macOS 配置目录映射
│   │   ├── format.c/h       # 格式注册表式识别与分发（driver 模式，内容嗅探）
│   │   ├── value.c/h        # 配置项模型与类型识别（含启用标记）
│   │   ├── writer.c/h       # 编辑写回：整文件渲染、统一目录备份（3 份轮转）、sudo 提权
│   │   └── parsers/
│   │       ├── common.c/h   # 节 + 键值对共享解析逻辑（注释「上方最近一条」）
│   │       ├── ini.c/h      # INI 解析器
│   │       ├── kv.c/h       # 扁平 key=value 解析器
│   │       ├── keyword.c/h  # 关键字-参数解析器（ssh_config）
│   │       ├── json.c/h     # JSON 解析器（json-glib，树形展示）
│   │       └── xml.c/h      # XML 解析器（GMarkup，元素树 + 属性，含 plist）
├── testdata/             # 各格式真实示例文件（单元测试 + 手动 GUI 验证）
└── tests/                # 单元测试（类型识别 / 解析器 / 目录扫描 / 写回与备份轮转）
```

---

## 🧭 Roadmap

- [x] v0.1：目录树扫描 + regedit 风格主界面（只读浏览）
- [x] v0.1：`INI` / 扁平 `KeyValue` 解析与类型识别
- [x] v0.2：`关键字-参数` 格式（ssh_config）、基于内容的格式嗅探
- [x] v0.2：备注「上方最近一条」、启用列、被注释配置识别
- [x] v0.2：man 说明面板、目录树过滤（超大/非文本/空目录）、shebang 文本兜底
- [x] v0.3：`JSON` 结构化格式支持（树形可展开列表）
- [x] v0.3：macOS 移植（路径映射 / man 兼容 / 状态持久化）与 `.app` 打包
- [ ] v0.3：搜索 / 过滤、类型强制显示
- [x] v0.4：编辑配置并**写回文件**（自动备份、安全校验），支持 **sudo 提权**（osascript 管理员授权）
- [x] v0.4：备份保留最近 **3 份**（`.bak`/`.bak.1`/`.bak.2` 数字轮转，最旧自动淘汰）
- [x] v0.4：界面强调色跟随 macOS 系统主色调（实时生效）；macOS 原生菜单栏（与应用内菜单共存）
- [x] v0.4：「计算机」根节点显示**本机机型图标**（按硬件型号匹配系统图标库）
- [ ] v0.5：`TOML` 结构化格式支持
- [ ] v0.6：对比 / 导出等增强工具

---

## 📜 许可

本项目使用 **GPL-3.0** 许可，详见 `LICENSE`。

---

*这是 macOS 的「配置即注册表」——把散落在 `/etc`、`~/Library/Preferences` 与 `/Library/Preferences` 中的文本与 plist 配置，以熟悉且友好的方式呈现出来。*
