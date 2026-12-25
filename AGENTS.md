# Chassis agent contract

公开仓库，Apache-2.0 许可。车规基础软件栈（C / CAN、LIN、以太网、诊断、存储、FBL），版权人 Ren Ji (ren.ji)。

## 必读真源

- 编码与注释规范：`docs/coding-standard.md`。每次写代码前读一遍，尤其是文件头、函数注释、命名三章。
- 分层与目录：`docs/architecture.md`。新模块先确定它属于哪一层。
- 阶段与顺序：`docs/roadmap.md`。
- 需求条目：`docs/requirements.md`，代码里的 `@srs` 必须能在这里找到。
- 配套配置工具：`turlamai-labs/casting`（Racket），生成 `<Module>_Cfg.h` 和 `<Module>_Cfg.c`。

## 硬性规则

- 所有模块只依据公开标准（ISO、SAE、AUTOSAR 规范）重新实现。版权人自己早期的实现（TPM、DSM、FBL、DoIP 等）和任何其他来源的源码（芯片厂商、商业 AUTOSAR 供应商、开源实现）都只做行为对照：遇到边界情况时看它们怎么处理，取最合理的做法，然后按本仓的设计和规范写出新的实现。不复制、不改写、不“照着重写”。
- 可读性是硬指标，与正确性同级。生成的配置代码和手写代码都要让没接触过本项目的人一眼读懂；规则见 `docs/architecture.md` 的“可读性规则”。
- 仓库里不出现任何公司的项目名、客户名、内部文档编号和真实的通信矩阵。
- 注释只用英文；代码文件只含 ASCII 字符。
- `config/generated/` 是工具输出，不手工编辑，不入库。
- 不提交二进制文件（`.a`、`.lib`、`.obj`、可执行文件、固件镜像）。
- 开发走分支和 PR，CI 通过后合并到 `main`。
- 信息安全（`Crypto`、安全启动、安全刷写、`SecOC`、`IdsM`）、OTA 和网关诊断与 `turlamai-labs/powertrain` 同步做：每个功能两仓各开一个 issue 并在正文互相引用；一端的设计定了，另一端的 issue 要更新依赖和接口约定。接口先写进两仓的 `docs/architecture.md`，再写代码。

## 验证底线

```bash
cmake -S . -B build && cmake --build build && ctest --test-dir build
racket tools/check-headers.rkt .
racket tools/joint-build.rkt casting=<casting checkout>   # 有 casting 检出时；CI 的 joint-build 作业也跑它
```

前两项都通过才算完成。新增模块必须同时带上单元测试。主机测试的配置输入是 `test/config/chassis-test.rkt`，`test/config/` 下其余的 `<Module>_Cfg.[ch]` 都是 casting 为它生成的输出（`Fbl_Cfg.h` 例外，casting 还不配置 FBL）：改了配置输入或 casting 的生成器，就用 casting 重新生成并把结果一起提交，不要手改生成文件。有 casting 检出时用 `tools/joint-build.rkt` 做联合验证，它重新生成、比对入库文件并跑主机测试；两仓的 CI 都跑它。

## 常用命令

```bash
cmake -S . -B build -DCMAKE_BUILD_TYPE=Debug
cmake --build build
./build/test/chassis_test
racket tools/check-headers.rkt .
```

## 提交说明

英文，祈使句，首行不超过 72 个字符。主题前缀：`crc:`、`det:`、`can:`、`dcm:`……模块名小写；跨模块用 `core:`、`docs:`、`ci:`、`build:`。
