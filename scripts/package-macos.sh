#!/bin/bash
# package-macos.sh —— 打包 macos-regedit 为 .app 与 .dmg，可选 Developer ID 签名 + 公证
#
# 用法：
#   ./scripts/package-macos.sh [builddir]
#
# 环境变量（可选）：
#   DEVELOPER_ID    签名身份（如 "Developer ID Application: 名字 (TEAMID)"）。
#                   默认自动从钥匙串查找 "Developer ID Application" 证书；
#                   找不到则退回 ad-hoc 签名（对外分发会有 Gatekeeper 警告）。
#   NOTARY_PROFILE  notarytool 钥匙串凭据 profile 名。设置后自动提交公证并附加票据。
#
# 首次公证前需先存储凭据（一次性，凭据仅存本机钥匙串）：
#   xcrun notarytool store-credentials "AC_PASSWORD" \
#       --apple-id 你的AppleID --team-id 你的TeamID \
#       --password 你的App专用密码
set -euo pipefail

cd "$(dirname "$0")/.."

APP_NAME="macos-regedit"
VERSION="0.1.0"
BUILD_DIR="${1:-builddir}"
BUNDLE="${APP_NAME}.app"
ICON="icons/AppIcon.icns"
ENTITLEMENTS="scripts/macos-regedit.entitlements"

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

# ---------- 签名 ----------
DEVELOPER_ID="${DEVELOPER_ID:-}"
if [[ -z "${DEVELOPER_ID}" ]]; then
    DEVELOPER_ID=$(security find-identity -v -p codesigning 2>/dev/null \
        | sed -n 's/.*"\(Developer ID Application: [^"]*\)".*/\1/p' | head -1)
fi

if [[ -n "${DEVELOPER_ID}" ]]; then
    codesign --force --options runtime --entitlements "${ENTITLEMENTS}" \
        --sign "${DEVELOPER_ID}" "${BUNDLE}"
    echo "已签名（Developer ID，Hardened Runtime）：${DEVELOPER_ID}"
else
    codesign --force --sign - "${BUNDLE}"
    echo "提示：未找到 Developer ID Application 证书，已退回 ad-hoc 签名（对外分发会有 Gatekeeper 警告）"
fi

# ---------- 公证（可选） ----------
if [[ -n "${NOTARY_PROFILE:-}" ]]; then
    # notarytool 只接受 .zip / .pkg / .dmg，先打包临时 zip 提交，
    # 成功后把票据 staple 回 .app，再基于已公证的 .app 生成 .dmg
    NOTARY_ZIP="${APP_NAME}-notary-submission.zip"
    ditto -c -k --keepParent "${BUNDLE}" "${NOTARY_ZIP}"
    echo "正在提交公证（${NOTARY_PROFILE}）..."
    xcrun notarytool submit "${NOTARY_ZIP}" --keychain-profile "${NOTARY_PROFILE}" --wait
    rm -f "${NOTARY_ZIP}"
    xcrun stapler staple "${BUNDLE}"
    echo "公证完成并已附加票据"
else
    echo "提示：未设置 NOTARY_PROFILE，跳过公证（设置后启动本脚本即可自动公证）"
fi

echo "已生成 ${BUNDLE}（运行：open ${BUNDLE}）"

# ---------- .dmg ----------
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
