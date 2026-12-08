# 英语学习 · VoiceTranslate

> **三分钟看懂**
> 1. 这是一个 **Windows 桌面英语学习工具**：中英翻译、背单词、拼写测验、短句翻译、听写/听力、词汇量测试，六个页面。
> 2. **C++17 + Qt 6 写的**，语音识别用 whisper.cpp 本地跑，不用联网；发音用系统 SAPI；翻译走 MyMemory 免费接口。
> 3. 词典是**离线 SQLite**（ECDICT 数据），断网也能查词、背单词、做测验、听写。
> 4. 仓库里**不含**两个大文件：语音模型（142 MB）和词典库（84 MB），跑起来要按下面「准备资源」自己下。
> 5. 构建：Visual Studio 2022+ + Qt 6.8.3(msvc2022_64) + CMake/Ninja，一条命令 `build.bat <你的 Qt 目录>`。

![翻译页](shots/readme/01-translate.png)

---

## 目录

- [功能](#功能)
- [快捷键](#快捷键)
- [技术栈](#技术栈)
- [架构](#架构)
- [准备资源（必须做）](#准备资源必须做)
- [构建](#构建)
- [运行与自测](#运行与自测)
- [数据文件放哪](#数据文件放哪)
- [踩过的坑](#踩过的坑)
- [第三方与许可](#第三方与许可)

---

## 功能

| 页面 | 做什么 |
|---|---|
| **翻译** | 输入中/英文单词或整句 → 出译文；可按住空格说话（whisper 离线识别后自动翻译） |
| **背单词** | 按 `{1,2,4,7,15,30}` 天的阶段间隔排复习队列；卡片翻面看释义，1/2/3 分「不认识·模糊·认识」定下次日期；可朗读、可导入词书 |
| **测验** | 「英译中选择」和「看中文拼写」两种模式；「练错词」只抽答错过的词，答错的题隔几道再问一遍 |
| **短句翻译** | 逐句对照，长句按 400 字符切块送翻译接口 |
| **听写·听力** | 播放读音 → 输入拼写 → 判分；或听一段录音后作答 |
| **词汇量** | 分档采样测验估算总词汇量，结果标 `±15%` 误差 |
| **取词** | 全局热键：选中/复制任意窗口里的英文，直接取词翻译 |
| **统计/导出** | 打卡日历热力图；导出错词本 `.txt`、学习数据备份 `.json`、当前词书 `.txt` |

| 背单词 | 测验 |
|---|---|
| ![](shots/readme/02-study.png) | ![](shots/readme/03-quiz.png) |

| 短句翻译 | 听写·听力 | 词汇量 |
|---|---|---|
| ![](shots/readme/04-sentence.png) | ![](shots/readme/05-listen.png) | ![](shots/readme/06-estimate.png) |

## 快捷键

默认值，可在 `Ctrl+K` 的快捷键设置里改（存进进度库，重启保留）。

| 键 | 作用 | 页面 |
|---|---|---|
| `空格`（按住） | 按住录音，松开识别 | 翻译 |
| `Ctrl+Enter` | 翻译 | 翻译 |
| `空格` | 显示释义（翻面） | 背单词 |
| `Ctrl+D` | 朗读当前单词 | 背单词 |
| `1` / `2` / `3` | 不认识 / 模糊 / 认识 | 背单词 |
| `Ctrl+I` | 导入词书 | 背单词 |
| `A` / `B` / `C` / `D` | 选对应选项（拼写模式下 `A` 定位输入框） | 测验 |
| `Ctrl+R` | 重播读音 | 听写·听力 |
| `Ctrl+Enter` | 提交并下一个 | 听写·听力 |
| `Ctrl+J` | 下一段 | 听写·听力 |
| `Ctrl+1` ~ `Ctrl+6` | 切到第 1~6 个页面 | 全局 |
| `Ctrl+K` | 打开快捷键设置 | 全局 |
| `Ctrl+Alt+X` | 全局取词翻译（任意窗口） | 系统级 |

> 注意 `空格` 在两个页面绑了两个不同动作（翻译页按住说话、背单词页翻面），`Ctrl+Enter` 也分属两个页面 —— 都按当前页面生效，不冲突。

## 技术栈

| 层 | 选型 | 说明 |
|---|---|---|
| 语言/UI | C++17 + Qt 6.8.3 | Widgets，无 QML；默认 Release |
| 构建 | CMake ≥ 3.20 + AUTOMOC + Ninja | 主构建 MSVC 2022；MinGW 也能编 |
| 语音识别 | [whisper.cpp](https://github.com/ggml-org/whisper.cpp) 1.9.6-dev | 静态链接，CPU 推理，离线 |
| 发音 | Windows SAPI（`ISpVoice`） | 用系统英文语音，不打包语音包 |
| 在线翻译 | MyMemory `api.mymemory.translated.net/get` | 免费、免 Key；长句按 400 字符切块 |
| 离线词典 | SQLite + ECDICT 数据 | 表 `stardict`，768,739 词条 |
| 学习进度 | SQLite（`QStandardPaths::AppDataLocation`/`study.db`） | 词表从词典库选 `tag LIKE '%cet4%'` |

## 架构

```
src/
  main.cpp            单实例（QLockFile）+ 日志到 debug.log + --page=N
  MainWindow.*        顶栏导航 + 全局状态行；findDataFile() 定位数据
  Dictionary.*        离线词典：只读打开 ecdict.db，表 stardict
  StudyStore.*        学习进度库 study.db；双向 ATTACH（prog.progress / dict.stardict）
  Translator.*        MyMemory 翻译，400 字符切块，块间并发
  SpeechRecognizer.*  whisper.cpp 上下文加载 + 推理
  AudioRecorder.*     winmm waveIn 录音（WAVE_MAPPER，回调里重排缓冲区）
  Speaker.*           SAPI 朗读（按 lang 属性挑英文语音）
  TakeWord.*          全局取词（Ctrl+Alt+X）
  Hotkeys.*           快捷键表 + 默认值 + 持久化
  HotkeysDialog.*     Ctrl+K 设置对话框
  StudyPage / QuizPage / SentencePage / ListenPage / EstimatePage  五个业务页
tools/
  study_selftest.cpp  进度库自测（词表、间隔、导出）
```

几个设计点：

- **数据路径不写死**。`findDataFile()` 依次找 `exe 目录`、`exe/..`、当前目录 —— 所以 clone 下来、把 `data/` `models/` 放在 exe 旁边就能跑，不需要改源码。
- **两个 SQLite 库互相 ATTACH**，词典连接里能看见 `prog.progress`，进度连接里能看见 `dict.stardict`，一条 SQL 就能做"按考试频率排序的 CET-4 单词 + 我的复习状态"联查。
- **缺资源不崩**。没有 `models/ggml-base.bin` 时状态行提示"语音功能不可用（文字翻译正常）"；没有词典库时背单词/测验页给出提示而不是闪退。
- **单实例**。`QLockFile` 锁在 `TempLocation/VoiceTranslate.lock`，第二个进程弹提示就退出，避免两个写同一个进度库。
- **`--page=N`** 启动直接跳第 N 页（0 起），自动化截图用。

## 准备资源（必须做）

仓库只带了**轻量**部分。这两个大文件要自己下，放到指定位置：

| 文件 | 大小 | 放到 | 怎么拿 |
|---|---|---|---|
| `ggml-base.bin` | ~142 MB | `models/ggml-base.bin` | whisper.cpp 官方脚本：先进 `third_party/whisper.cpp`，执行 `.\models\download-ggml-model.cmd base ..\..\models`（**第 2 个参数一定要写**，否则默认下到 `third_party/whisper.cpp/models/`，程序找不到）；脚本走 BITS 下载、超时/代理环境下可能失败，那就直接下 [ggml-base.bin](https://huggingface.co/ggerganov/whisper.cpp/tree/main) 放到仓库根 `models/` |
| `ecdict.db` | ~84 MB | `data/ecdict.db` | 见下面「自己造 ecdict.db」 |

### 自己造 ecdict.db

程序只认表 `stardict`，列固定为 8 个。从 ECDICT 的 `stardict.csv` 导入即可：

```sql
-- sqlite3 里执行
CREATE TABLE stardict(
    word TEXT PRIMARY KEY, phonetic TEXT, translation TEXT, pos TEXT,
    collins INTEGER, frq INTEGER, exchange TEXT, tag TEXT);
CREATE INDEX idx_word_nocase ON stardict(word COLLATE NOCASE);

.mode csv
.import --skip 1 stardict.csv stardict   -- 需要先打开 CSV 的 UTF-8 引号模式
```

CSV 列序与表一致（ECDICT 原版 `stardict.csv` 就是 `word,phonetic,definition,translation,pos,collins,oxford,tag,bnc,frq,exchange,detail,audio`），导入时用 `.import` 的列映射把用到的几列对上即可；最省事的做法是在 Python 里用 `sqlite3` + `csv` 逐行写，字段直接按上表 8 列。

> 注意 `tools/ecdict.sqlite`（126 MB）是 ECDICT **上游较新的库**，表结构是 `entries` / `focus_word_list_*` 那一套，**不是**本程序用的 8 列 `stardict`。别直接改名当 `data/ecdict.db` 用，要按上面的表结构转换一次。

**没有词典库也能跑**：翻译页照常（走在线接口），只是背单词/测验/听写没有词表。

> `data/examples.tsv`（2,197 条例句，`单词<TAB>句子<TAB>译文`）**已经提交在仓库里**，不用额外下。

## 构建

环境：Windows 10/11 x64、Visual Studio 2022 或更新（含 C++ 工具链）、Qt 6.8.3 msvc2022_64、CMake ≥ 3.20、Ninja。

**一条命令**（用仓库里的 `build.bat`，参数是你的 Qt 目录）：

```bat
build.bat D:/Qt/6.8.3/msvc2022_64
```

`build.bat` 自己做的事：

1. 用 `vswhere` 自动找本机最新一个带 C++ 工具链的 Visual Studio（VS 2022 / 2025 / 更高版本都行），调 `vcvars64.bat`，不用手改路径；
2. Qt 目录按 **参数 1 → 环境变量 `QTDIR` → 默认 `D:/Qt/6.8.3/msvc2022_64`** 的顺序取，找不到会直接报错并提示用法；
3. 把 VS 自带的 `ninja.exe` 补进 PATH（`vcvars64` 可能截断 PATH，见下面「踩过的坑」第 1 条），然后 configure + build。

不传参数、也没设 `QTDIR` 时，会试默认的 `D:/Qt/6.8.3/msvc2022_64`；你的 Qt 装别处就得显式给。

手写命令（等价）：

```bat
call "C:\Program Files\Microsoft Visual Studio\2022\Community\VC\Auxiliary\Build\vcvars64.bat"
cmake -S . -B build -G Ninja -DCMAKE_BUILD_TYPE=Release -DCMAKE_PREFIX_PATH=D:/Qt/6.8.3/msvc2022_64
cmake --build build
```

产物：`build/VoiceTranslate.exe`（POST_BUILD 会把 `models/`、`data/` 拷到 exe 旁边；`models/` 不存在时跳过、构建照常成功，只是没有语音功能）。

用 MinGW 的话换成 `-DCMAKE_PREFIX_PATH=D:/Qt/6.8.3/mingw_64 -G "MinGW Makefiles"` 即可，代码里没有 MSVC 专属语法（`/utf-8` 只在 MSVC 分支加）。

## 运行与自测

```bat
build\VoiceTranslate.exe            :: 正常启动
build\VoiceTranslate.exe --page=4   :: 直接开听写页（0 翻译 1 背单词 2 测验 3 短句 4 听写 5 词汇量）
build\study_selftest.exe            :: 进度库自测：词表数量、间隔、导出
```

## 数据文件放哪

| 文件 | 位置 | 说明 |
|---|---|---|
| `data/ecdict.db` | 仓库根 `data/`（或 exe 旁） | 只读打开 |
| `models/ggml-base.bin` | 仓库根 `models/`（或 exe 旁） | 只读 |
| `data/examples.tsv` | 仓库根 `data/` | 例句 |
| `study.db` | `%LOCALAPPDATA%\VoiceTranslate\study.db` | 你的学习进度、快捷键设置；删掉即重置 |
| `debug.log` | exe 同级目录 | 运行日志 |

## 踩过的坑

记下来省得别人再撞一遍：

1. **vcvars64 会截断 PATH**（8191 字符上限）。如果 CMake/Ninja/cl 报找不到，就在批处理里手动补上 MSVC 和 CMake/Ninja 的目录。
2. **中文源码必须 `/utf-8`**。MSVC 默认按本地代码页读源文件，中文字面量会乱码；CMake 里已经对 MSVC 加了 `/utf-8`。
3. **qt6 控件不吃 SendKeys/UIA**。想程序化截图只能用 `PrintWindow(hwnd, hdc, 2)`；并且截图进程要先 `SetProcessDpiAwarenessContext(-4)`（Per-Monitor V2），否则高分屏下窗口坐标和位图对不上。
4. **whisper 子模块没有 .git**。`cmake/build-info.cmake` 会在目录里跑 `git rev-parse`，而这里的外层仓库不是子模块 —— 会打印 `BUILD_COMMIT unknown`，**无害**，编译照常。
5. **MyMemory 有长度限制**。单次请求超过约 500 字节会被截断/报错，所以 `Translator` 按 400 字符切块并发提交，再拼回来。
6. **whisper 静态链接**。`BUILD_SHARED_LIBS OFF` + 关掉 tests/examples/server，否则编出一堆用不上的目标、还会拖慢构建。

## 第三方与许可

| 组件 | 许可 |
|---|---|
| [whisper.cpp](https://github.com/ggml-org/whisper.cpp) | MIT（(c) 2023-2026 The ggml authors），源码在 `third_party/whisper.cpp` |
| Qt 6 | LGPLv3 / 商业双许可，**动态链接**使用 |
| ECDICT 词典数据 | 上游 ECDICT 按其仓库声明（CC-BY-SA 等，以其 LICENSE 为准）；`ecdict.db` 不随仓库分发 |
| MyMemory 翻译接口 | 免费额度，按 api.mymemory.translated.net 使用条款，请勿压测 |
| Windows SAPI | 系统组件，随 Windows 提供 |

本仓库代码许可见根目录 `LICENSE`。
