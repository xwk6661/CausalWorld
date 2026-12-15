# 12_Git双端同步与手动发布

> **文档性质**：B 类工程规约 — 腾讯工蜂主开发 + GitHub 只读镜像的双远端同步、手动触发、校验与故障排查的**唯一权威定义**。
> **适用对象**：本地开发者、AI Agent、GitHub 协作者与交接维护人。
> **更新日期**：2026-12-15
> **关联文档**：[01_研发状态与交接看板.md](01_研发状态与交接看板.md)｜[02_环境构建与自动化测试规约.md](02_环境构建与自动化测试规约.md)｜[GEMINI.md](../../GEMINI.md)。

---

## 1. 远端拓扑与前提

| 远端 | 地址 | 用途 | 本地推送 |
| :--- | :--- | :--- | :--- |
| `origin` | `https://git.code.tencent.com/xwk6661/CausalWorld.git` | 国内主开发库 | 允许，日常唯一推送目标 |
| `github` | `https://github.com/xwk6661/TheCovertWeb.git` | 海外公开镜像 | 默认 `no_push`，仅用于拉取与比对 |

以下云端配置必须处于有效状态，否则手动同步会失败：

1. GitHub Actions 工作流 `Sync TGit and GitHub`（`.github/workflows/sync-tgit.yml`）为 `active`。
2. GitHub Secret `TGIT_SSH_KEY` 已配置，且对应工蜂个人 SSH 公钥。
3. GitHub Actions 权限为 `Read and write permissions`。
4. 本地 `origin/master` 正常跟踪工蜂；`github` 远端的推送地址保持 `no_push`。

> **未部署 SCF Webhook 时，工蜂推送不会自动同步到 GitHub。** 每次推完工蜂后，必须按本文手动触发一次。

---

## 2. 日常发布流程（无 SCF）

### 2.1 推送到工蜂

```powershell
cd <ProjectRoot>
git push origin master
```

### 2.2 手动触发 TGit -> GitHub

在 GitHub 网页操作：

1. 打开 `https://github.com/xwk6661/TheCovertWeb/actions/workflows/sync-tgit.yml`。
2. 点击 **Run workflow**。
3. 分支选择 `master`。
4. `direction` 选择 `tgit_to_github`。
5. 点击 **Run workflow**，等待运行完成。

或使用已登录的 GitHub CLI：

```powershell
gh workflow run sync-tgit.yml `
  --repo xwk6661/TheCovertWeb `
  --ref master `
  -f direction=tgit_to_github
```

### 2.3 等待并确认结果

```powershell
gh run list --workflow sync-tgit.yml --repo xwk6661/TheCovertWeb --limit 1
gh run watch <RUN_ID> --repo xwk6661/TheCovertWeb
```

运行状态必须为 `success`。若为 `failure`，按第 6 节排查。

---

## 3. 同步方向

| `direction` | 行为 | 适用场景 |
| :--- | :--- | :--- |
| `tgit_to_github` | 仅当 GitHub `master` 是工蜂 `master` 的祖先时，快进 GitHub | 本地推完工蜂后的日常发布 |
| `github_to_tgit` | 仅当工蜂 `master` 是 GitHub `master` 的祖先时，快进工蜂 | GitHub 网页合并 PR 后回推工蜂 |
| `auto` | 自动判断哪边领先并快进 | 不确定方向时的默认值 |

> **`auto` 不会解决历史分叉。** 两侧各有独立提交时，工作流会主动报错并退出；此时必须在本地合并后再推工蜂，不能强推。

工作流在同步 `master` 时会同时推送标签；GitHub 侧的 `ai/**`、`gemini/**`、`antigravity/**` 分支也会通过 `push` 事件回推到工蜂。

---

## 4. 同步结果校验

分别读取两侧 `master` 的 SHA：

```powershell
git ls-remote https://git.code.tencent.com/xwk6661/CausalWorld.git refs/heads/master
git ls-remote https://github.com/xwk6661/TheCovertWeb.git refs/heads/master
```

两行 SHA 完全一致，表示 GitHub 已对齐工蜂。也可在本地执行：

```powershell
git fetch origin
git rev-parse HEAD origin/master
git log --oneline -1 origin/master
```

---

## 5. GitHub -> TGit 回推

GitHub 网页端在 `ai/*`、`gemini/*`、`antigravity/*` 分支提交或合并 PR 后，`push` 事件会自动把该分支回推到工蜂。

若需要手动把 GitHub `master` 回推工蜂：

```powershell
gh workflow run sync-tgit.yml `
  --repo xwk6661/TheCovertWeb `
  --ref master `
  -f direction=github_to_tgit
```

本地拉回云端改动时使用：

```powershell
git fetch github
git log --oneline -5 github/master
```

`github` 远端只读，禁止把本地日常提交直接推到该远端。

---

## 6. 故障排查

| 现象 | 可能原因 | 处理 |
| :--- | :--- | :--- |
| Actions 列表中没有工作流 | 工作流文件未合入 `master`，或被禁用 | 确认 `.github/workflows/sync-tgit.yml` 存在；执行 `gh workflow enable sync-tgit.yml --repo xwk6661/TheCovertWeb` |
| `Missing TGIT_SSH_KEY` | GitHub Secret 未配置或名称不一致 | 在仓库 Settings -> Secrets and variables -> Actions 中配置 `TGIT_SSH_KEY` |
| 推工蜂报 `Permission denied (publickey)` | SSH 算法或公钥不匹配 | 工蜂仅支持 RSA；SSH 命令需带 `HostKeyAlgorithms +ssh-rsa` 与 `PubkeyAcceptedAlgorithms +ssh-rsa` |
| `refusing to allow ... workflow ... without workflows permission` | 提交修改了 `.github/workflows/*.yml`，`GITHUB_TOKEN` 无 `workflow` 权限 | 使用带 `workflow` 权限的 PAT 或 `gh` 凭据在本地直接推 GitHub；日常源码/文档提交不受影响 |
| `master branches have diverged` | 工蜂与 GitHub 各自产生了不同提交 | 本地 `git fetch origin`、`git fetch github`，合并后推 `origin master`，再手动触发同步 |
| Actions 成功但 GitHub SHA 未变化 | 触发方向选错，或两侧本来已一致 | 查看运行日志中的 `already in sync` / `Fast-forwarding` 行；改用 `tgit_to_github` 重试 |

### 6.1 应急直推 GitHub（不推荐）

仅当 Actions 不可用且确实需要发布时，可临时绕过本地 `no_push` 限制：

```powershell
git fetch origin master
git push https://github.com/xwk6661/TheCovertWeb.git origin/master:refs/heads/master
```

该命令会直接写 GitHub，必须使用具备仓库写权限的凭据。执行后应确认 `github` 远端仍为 `no_push`，并确认工蜂仍为权威源。

---

## 7. 红线

1. **`MUST`** 日常只推 `origin`（工蜂），由 GitHub Actions 负责镜像同步。
2. **`MUST NOT`** 把 `github` 远端的本地推送地址改回可写，除非执行第 6.1 节的应急操作且事后恢复。
3. **`MUST NOT`** 在两侧历史分叉时使用 `--force`；必须先本地合并并跑离线校验。
4. **`MUST NOT`** 把 API Key、Token、私钥写入任何文档或 Git 跟踪文件。
5. **`MUST`** 每次手动同步后核对两侧 `master` SHA，确认一致再结束发布。

