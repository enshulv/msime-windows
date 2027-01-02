# 决策：dev 与 nightly 包的基线版本取正式版标签

Status: implemented

## 决策

- `scripts/dev-build-version.py` 的基线是当前提交历史里最高的 `v主.次.修` 标签与 `version.txt` 两者中较高的一个。
- GitHub Actions 上浅克隆或历史里没有正式版标签时构建失败；本地则退回手头的值并在标准错误提示。
- `dev-build.yml` 与 `nightly.yml` 各用一个 `version` 任务完整检出并算一次版本号，其余任务取它的输出。fork 上先从上游仓匿名拉 `v*` 标签。

## 理由

- 正式版直接在 `develop` 的提交上打标签发布，`version.txt` 没有随之更新，dev 包停在旧版本号上，winget 一类工具会一直提示更新（[#1762](https://github.com/metasequoiaime/MSIME-Windows/issues/1762)）。
- 只算一次：同一次 run 的各任务版本号一致，跨零点或中途打了新标签也不会分叉，也只有一个任务需要完整历史。
- 用环境变量区分 CI 与本地：新增的构建任务直接调脚本而忘了拉完整历史时照样失败，不靠记得加参数。
- fork 不一定带标签，带的也可能过期。

## 排除方案

- 靠人回写 `version.txt`：会再过期。
- 每个任务各自 `fetch-depth: 0`：步骤重复多处，且各任务看到的标签可能不同。
- CI 拿不到标签时退回 `version.txt`：版本号会无声变旧。

## 相关

- [#1762](https://github.com/metasequoiaime/MSIME-Windows/issues/1762)
