#!/bin/bash
# Archive the native macOS Resampler app and upload it to TestFlight processing
# for App Store Connect app 6848428066 (com.blamsoft.ResamplerMac).
# Signs with Apple Distribution certificate 3YV6Y99BS6. Does not create or
# revoke certificates, submit for review, change pricing, or add testers.
# Secrets are read from the environment and are never printed.
set -euo pipefail

ROOT="$(CDPATH= cd -- "$(dirname "$0")/.." && pwd)"
cd "$ROOT"

: "${ASC_KEY_ID:?}"
: "${ASC_ISSUER_ID:?}"
: "${ASC_KEY_P8:?}"
: "${IOS_DIST_P12_BASE64:?}"
: "${IOS_DIST_P12_PASSWORD:?}"

TEAM="572SWLVR4Z"
WORK="${RUNNER_TEMP:-/tmp}/resampler-mac-testflight"
rm -rf "$WORK"
mkdir -p "$WORK/private_keys" "$WORK/signing"
umask 077
printf '%s\n' "$ASC_KEY_P8" > "$WORK/private_keys/AuthKey_${ASC_KEY_ID}.p8"
chmod 600 "$WORK/private_keys/AuthKey_${ASC_KEY_ID}.p8"
export ASC_KEY_PATH="$WORK/private_keys/AuthKey_${ASC_KEY_ID}.p8"

scrub() {
    grep -v -e 'BEGIN PRIVATE' -e 'BEGIN CERTIFICATE' -e 'BEGIN RSA' -e 'END PRIVATE' -e 'END CERTIFICATE' -e 'END RSA' || true
}

fail_logs() {
    echo "---- xcodebuild (tail) ----"
    if [ -f "$WORK/xcodebuild.log" ]; then
        tail -n 80 "$WORK/xcodebuild.log" | scrub
    fi
}

echo "Team ID: $TEAM"
python3 "$ROOT/scripts/asc_api.py" mac-prereq
python3 "$ROOT/scripts/asc_api.py" refresh-mac-profiles "$WORK/signing"

echo "Checking for a Mac Installer Distribution certificate"
set +e
python3 "$ROOT/scripts/asc_api.py" mac-installer-certs >"$WORK/installer-certs.txt"
installer_status=$?
set -e
if [ "$installer_status" -ne 0 ]; then
    cat <<'EOF'
No Mac Installer Distribution certificate is on the team.

The Mac App Store profiles for com.blamsoft.ResamplerMac and
com.blamsoft.ResamplerMac.AppExtension were created for Apple Distribution
certificate 3YV6Y99BS6. The package still has to be signed with a Mac Installer
Distribution certificate. This workflow does not create one and does not revoke
any certificate. Create that certificate on the Apple Developer site and export
its private key before uploading.
EOF
    exit "$installer_status"
fi
echo "Mac Installer Distribution certificate ids:"
cat "$WORK/installer-certs.txt"

printf '%s' "$IOS_DIST_P12_BASE64" | tr -d '[:space:]' | base64 -D > "$WORK/signing/dist.p12"
chmod 600 "$WORK/signing/dist.p12"
if [ ! -s "$WORK/signing/dist.p12" ]; then
    echo "IOS_DIST_P12_BASE64 did not decode to a certificate file"
    exit 1
fi

KC="$WORK/build.keychain"
KCPASS="$(openssl rand -hex 16)"
security create-keychain -p "$KCPASS" "$KC"
security default-keychain -s "$KC"
security unlock-keychain -p "$KCPASS" "$KC"
security set-keychain-settings -lut 3600 "$KC"
security list-keychains -d user -s "$KC"
security import "$WORK/signing/dist.p12" -k "$KC" -P "$IOS_DIST_P12_PASSWORD" -f pkcs12 -A \
    -T /usr/bin/codesign -T /usr/bin/security -T /usr/bin/productbuild -T /usr/bin/xcodebuild >/dev/null
security set-key-partition-list -S apple-tool:,apple:,codesign:,productbuild: -s -k "$KCPASS" "$KC" >/dev/null
security find-identity -v -p codesigning "$KC" | grep -e 'Apple Distribution' -e 'valid identities' || true

INSTALLER_NAME="$(security find-identity -v -p basic "$KC" | sed -n 's/.*"\(3rd Party Mac Developer Installer:.*\)"/\1/p; s/.*"\(Mac Installer Distribution:.*\)"/\1/p' | head -n 1)"
if [ -z "$INSTALLER_NAME" ]; then
    cat <<'EOF'
A Mac Installer Distribution certificate exists on the team, but its private key
is not in IOS_DIST_P12_BASE64. That secret holds Apple Distribution 3YV6Y99BS6
only. This workflow will not create another certificate. Export the installer
certificate and its private key, and provide them to this job, before the .pkg
can be signed.
EOF
    echo "Installer certificate ids on the team:"
    cat "$WORK/installer-certs.txt"
    exit 2
fi
echo "installer identity: $INSTALLER_NAME"

PROFILES="$HOME/Library/MobileDevice/Provisioning Profiles"
mkdir -p "$PROFILES"
for prov in "$WORK/signing/app.provisionprofile" "$WORK/signing/extension.provisionprofile"; do
    security cms -D -i "$prov" > "$WORK/profile.plist"
    UUID="$(/usr/libexec/PlistBuddy -c 'Print UUID' "$WORK/profile.plist")"
    cp "$prov" "$PROFILES/$UUID.provisionprofile"
    echo "installed profile $UUID"
done

ARCHIVE="$WORK/ResamplerMac.xcarchive"
rm -rf "$ARCHIVE"
set +e
xcodebuild \
    -project "$ROOT/Resampler/AudioUnit/Resampler.xcodeproj" \
    -scheme ResamplerMac \
    -configuration Release \
    -destination "generic/platform=macOS" \
    -archivePath "$ARCHIVE" \
    archive \
    CODE_SIGN_STYLE=Manual \
    "CODE_SIGN_IDENTITY=Apple Distribution" \
    DEVELOPMENT_TEAM="$TEAM" \
    >"$WORK/xcodebuild.log" 2>&1
archive_status=$?
set -e
if [ "$archive_status" -ne 0 ]; then
    echo "archive failed"
    fail_logs
    exit "$archive_status"
fi

VERSION="$(/usr/libexec/PlistBuddy -c 'Print :ApplicationProperties:CFBundleShortVersionString' "$ARCHIVE/Info.plist")"
BUILD="$(/usr/libexec/PlistBuddy -c 'Print :ApplicationProperties:CFBundleVersion' "$ARCHIVE/Info.plist")"
echo "archived ResamplerMac $VERSION ($BUILD)"

# App Store Connect rejects a Mac app without an ICNS icon that includes
# 512pt@2x (error 90236). The Mac target has no asset catalog, so add the icon
# built from the existing 1024x1024 App Store icon and sign the archive again.
APP="$ARCHIVE/Products/Applications/ResamplerMac.app"
mkdir -p "$APP/Contents/Resources"
cp "$ROOT/Resampler/AudioUnit/ResamplerMac/AppIcon.icns" "$APP/Contents/Resources/AppIcon.icns"
/usr/libexec/PlistBuddy -c 'Delete :CFBundleIconFile' "$APP/Contents/Info.plist" >/dev/null 2>&1 || true
/usr/libexec/PlistBuddy -c 'Add :CFBundleIconFile string AppIcon' "$APP/Contents/Info.plist"
DIST_ID="$(security find-identity -v -p codesigning "$KC" | sed -n 's/.*) \([0-9A-F]*\) "Apple Distribution:.*/\1/p' | head -n 1)"
if [ -z "$DIST_ID" ]; then
    echo "Apple Distribution identity not found for re-signing"
    exit 1
fi
APPEX="$APP/Contents/PlugIns/ResamplerMacExtension.appex"
FW="$APP/Contents/Frameworks/ResamplerMac.framework"
if [ -d "$FW" ]; then
    codesign --force --timestamp --sign "$DIST_ID" "$FW"
fi
codesign --force --timestamp --options runtime --entitlements "$ROOT/Resampler/AudioUnit/ResamplerMacExtension/ResamplerMacExtension.entitlements" --sign "$DIST_ID" "$APPEX"
codesign --force --timestamp --options runtime --entitlements "$ROOT/Resampler/AudioUnit/ResamplerMac/ResamplerMac.entitlements" --sign "$DIST_ID" "$APP"
codesign --verify --deep --strict "$APP"
echo "added AppIcon.icns and re-signed the archive"

# App Store Connect rejects packages holding files only root can read (error
# 90255). Make sure every file and directory in the archived app is readable.
chmod -R a+rX "$APP"

# The script sets umask 077 to protect the signing files, which also makes the
# files xcodebuild writes during export readable only by their owner (error
# 90255). Use a normal umask for the export and upload.
umask 022

cat >"$WORK/ExportOptions.plist" <<EOF
<?xml version="1.0" encoding="UTF-8"?>
<!DOCTYPE plist PUBLIC "-//Apple//DTD PLIST 1.0//EN" "http://www.apple.com/DTDs/PropertyList-1.0.dtd">
<plist version="1.0">
<dict>
  <key>method</key>
  <string>app-store-connect</string>
  <key>destination</key>
  <string>upload</string>
  <key>signingStyle</key>
  <string>manual</string>
  <key>teamID</key>
  <string>${TEAM}</string>
  <key>signingCertificate</key>
  <string>Apple Distribution</string>
  <key>installerSigningCertificate</key>
  <string>${INSTALLER_NAME}</string>
  <key>uploadSymbols</key>
  <true/>
  <key>manageAppVersionAndBuildNumber</key>
  <false/>
  <key>provisioningProfiles</key>
  <dict>
    <key>com.blamsoft.ResamplerMac</key>
    <string>Resampler Mac App Store</string>
    <key>com.blamsoft.ResamplerMac.AppExtension</key>
    <string>Resampler Mac Extension App Store</string>
  </dict>
</dict>
</plist>
EOF

set +e
xcodebuild \
    -exportArchive \
    -archivePath "$ARCHIVE" \
    -exportPath "$WORK/export" \
    -exportOptionsPlist "$WORK/ExportOptions.plist" \
    -authenticationKeyPath "$ASC_KEY_PATH" \
    -authenticationKeyID "$ASC_KEY_ID" \
    -authenticationKeyIssuerID "$ASC_ISSUER_ID" \
    >>"$WORK/xcodebuild.log" 2>&1
export_status=$?
set -e
if [ "$export_status" -ne 0 ]; then
    echo "export/upload failed"
    fail_logs
    exit "$export_status"
fi
echo "uploaded (manual) $VERSION ($BUILD) to app 6848428066"
