#!/usr/bin/env bash
# 部署 cchess 到 VPS (canju.contextlm.top)
# 用法: 在 VPS 上执行, 或从本地 rsync 后执行
set -euo pipefail

INSTALL_DIR=/opt/cchess
WEB_DIR=/var/www/canju
SCRIPT_DIR="$(cd "$(dirname "$0")/.." && pwd)"

echo "=== 1. 安装系统依赖 ==="
apt-get update -qq
apt-get install -y -qq cmake ninja-build g++ libcpp-httplib-dev nlohmann-json3-dev fairy-stockfish caddy 2>/dev/null || true
# caddy 不需要, 只装 nginx 已有的
apt-get install -y -qq certbot python3-certbot-nginx 2>/dev/null || true

echo "=== 2. 获取引擎 ==="
if [ ! -f "$INSTALL_DIR/pikafish" ]; then
    cd "$SCRIPT_DIR/engine"
    bash fetch_engine.sh || true
    cd "$SCRIPT_DIR"
fi

echo "=== 3. 构建 ==="
cmake -S "$SCRIPT_DIR" -B "$SCRIPT_DIR/build" -G Ninja -DCMAKE_BUILD_TYPE=Release
cmake --build "$SCRIPT_DIR/build" --target server

echo "=== 4. 安装文件 ==="
mkdir -p "$INSTALL_DIR" "$WEB_DIR"
cp "$SCRIPT_DIR/build/backend/server" "$INSTALL_DIR/server"
if [ -f "$SCRIPT_DIR/engine/pikafish" ]; then
    cp -L "$SCRIPT_DIR/engine/pikafish" "$INSTALL_DIR/pikafish"
    chmod +x "$INSTALL_DIR/pikafish"
fi
# 前端构建
cd "$SCRIPT_DIR/frontend"
if command -v pnpm >/dev/null 2>&1; then
    pnpm install --frozen-lockfile 2>/dev/null || pnpm install
    pnpm build
elif command -v npm >/dev/null 2>&1; then
    npm install
    npm run build
fi
cp -r "$SCRIPT_DIR/frontend/dist/"* "$WEB_DIR/"
cd "$SCRIPT_DIR"

echo "=== 5. 安装 systemd 服务 ==="
cp "$SCRIPT_DIR/deploy/cchess.service" /etc/systemd/system/cchess.service
systemctl daemon-reload
systemctl enable cchess
systemctl restart cchess
sleep 1
systemctl is-active cchess && echo "cchess 服务已启动" || { echo "cchess 启动失败"; journalctl -u cchess --no-pager -n 20; exit 1; }

echo "=== 6. 安装 nginx 配置 ==="
cp "$SCRIPT_DIR/deploy/nginx-canju.conf" /etc/nginx/conf.d/canju.conf
nginx -t && systemctl reload nginx

echo "=== 7. 签发证书 ==="
if ! certbot certificates --text 2>/dev/null | grep -q 'canju.contextlm.top'; then
    certbot --nginx -d canju.contextlm.top --non-interactive --agree-tos --register-unsafely-without-email || true
fi
systemctl reload nginx

echo "=== 8. 健康检查 ==="
sleep 2
if curl -sf --max-time 10 "http://127.0.0.1:8080/api/moves?fen=9/9/9/9/9/9/9/9/9/9%20w%20-%20-%200%201" >/dev/null; then
    echo "后端 8080: OK"
else
    echo "后端 8080: 失败"
fi
if curl -sf --max-time 10 "https://canju.contextlm.top/api/moves?fen=9/9/9/9/9/9/9/9/9/9%20w%20-%20-%200%201" >/dev/null; then
    echo "HTTPS canju.contextlm.top: OK"
else
    echo "HTTPS canju.contextlm.top: 待 DNS/CF 生效后重试"
fi
echo "=== 部署完成 ==="