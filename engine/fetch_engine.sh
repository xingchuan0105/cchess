#!/usr/bin/env bash
# 获取 UCI 象棋引擎, 优先 Pikafish, 失败则回退 apt 的 fairy-stockfish。
# 结果软链到 engine/pikafish (analyze/服务端默认路径)。
set -euo pipefail
cd "$(dirname "$0")"
mkdir -p .

pick_pikafish_asset() {
    local arch cpu
    arch="$(uname -m)"
    cpu="$(grep -o -m1 -E 'avx512|bmi2|avx2' /proc/cpuinfo 2>/dev/null | sort -u | head -1 || true)"
    echo "${arch}-${cpu}"
}

if command -v pikafish >/dev/null 2>&1; then
    ln -sf "$(command -v pikafish)" pikafish
    echo "已链接系统 pikafish"; exit 0
fi

if curl -sL --connect-timeout 6 --max-time 15 -o /dev/null https://github.com; then
    echo "尝试从 GitHub 下载 Pikafish..."
    TAG="$(curl -sL https://api.github.com/repos/official-pikafish/Pikafish/releases/latest \
           | grep '"tag_name"' | head -1 | cut -d'"' -f4)"
    [ -n "${TAG:-}" ] || TAG="master"
    for variant in bmi2 avx2; do
        url="https://github.com/official-pikafish/Pikafish/releases/download/${TAG}/pikafish-x86_64-${variant}"
        if curl -fL --connect-timeout 10 --max-time 120 -o pikafish "$url"; then
            chmod +x pikafish
            echo "已下载 Pikafish (${variant}) @ ${TAG}"
            exit 0
        fi
    done
    echo "GitHub 下载失败, 回退 fairy-stockfish"
fi

# 回退: apt 安装 fairy-stockfish (支持 xiangqi 变体)
if command -v fairy-stockfish >/dev/null 2>&1; then :; else
    sudo apt-get install -y fairy-stockfish
fi
ln -sf "$(command -v fairy-stockfish)" pikafish
echo "已链接 fairy-stockfish (需 --variant xiangqi, 程序已默认)"
