#!/bin/bash
# package-macos.sh —— 将 macos-regedit 打包为 macOS .app 包
#
# 用法：
#   ./scripts/package-macos.sh             # 使用 builddir 中的产物
#   ./scripts/package-macos.sh <builddir>  # 指定构建目录
set -euo pipefail

cd "$(dirname "$0")/.."

APP_NAME="macos-regedit"
VERSION="0.1.0"
BUILD_DIR="${1:-builddir}"
BUNDLE="${APP_NAME}.app"
ICON="icons/AppIcon.icns"

BIN="${BUILD_DIR}/${APP_NAME}"
if [[ ! -x "${BIN}" ]]; then
    echo "错误：未找到可执行文件 ${BIN}，请先执行 meson compile -C ${BUILD_DIR}" >&2
    exit 1
fi

rm -rf "${BUNDLE}"
mkdir -p "${BUNDLE}/Contents/MacOS" "${BUNDLE}/Contents/Resources"

cp "${BIN}" "${BUNDLE}/Contents/MacOS/${APP_NAME}"
if [[ -f "${ICON}" ]]; then
    cp "${ICON}" "${BUNDLE}/Contents/Resources/AppIcon.icns"
fi

cat > "${BUNDLE}/Contents/Info.plist" <<'PLIST'
<?xml version="1.0" encoding="UTF-8"?>
<!DOCTYPE plist PUBLIC "-//Apple//DTD PLIST 1.0//EN" "http://www.apple.com/DTDs/PropertyList-1.0.dtd">
<plist version="1.0">
<dict>
    <key>CFBundleName</key>
    <string>macos-regedit</string>
    <key>CFBundleDisplayName</key>
    <string>注册表编辑器</string>
    <key>CFBundleIdentifier</key>
    <string>org.macos-regedit.app</string>
    <key>CFBundleExecutable</key>
    <string>macos-regedit</string>
    <key>CFBundlePackageType</key>
    <string>APPL</string>
    <key>CFBundleShortVersionString</key>
    <string>0.1.0</string>
    <key>CFBundleVersion</key>
    <string>1</string>
    <key>CFBundleIconFile</key>
    <string>AppIcon</string>
    <key>LSMinimumSystemVersion</key>
    <string>11.0</string>
    <key>NSHighResolutionCapable</key>
    <true/>
    <key>LSApplicationCategoryType</key>
    <string>public.app-category.developer-tools</string>
</dict>
</plist>
PLIST

codesign --force --deep --sign - "${BUNDLE}" 2>/dev/null || \
    echo "警告：ad-hoc 签名失败（不影响本地运行）" >&2

echo "已生成 ${BUNDLE}（运行：open ${BUNDLE}）"

# 生成 .dmg（内含 .app 与 Applications 快捷方式，便于拖入 Applications 安装）
DMG="${APP_NAME}-v${VERSION}-macos-arm64.dmg"
STAGING="dmg-staging-${APP_NAME}"
rm -rf "${STAGING}"
mkdir -p "${STAGING}"
cp -R "${BUNDLE}" "${STAGING}/"
ln -s /Applications "${STAGING}/Applications"
hdiutil create -volname "${APP_NAME}" -srcfolder "${STAGING}" -ov \
    -format UDZO "${DMG}" >/dev/null
rm -rf "${STAGING}"

echo "已生成 ${DMG}（安装：打开后把 ${APP_NAME}.app 拖入 Applications）"
