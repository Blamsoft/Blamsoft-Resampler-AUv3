#!/bin/bash
# Archive the native macOS Resampler app and upload it to TestFlight processing.
# Does not submit for review, change pricing, or add testers.
# Secrets are read from the environment and are never printed.
set -euo pipefail

ROOT="$(CDPATH= cd -- "$(dirname "$0")/.." && pwd)"
cd "$ROOT"

: "${ASC_KEY_ID:?}"
: "${ASC_ISSUER_ID:?}"
: "${ASC_KEY_P8:?}"

WORK="${RUNNER_TEMP:-/tmp}/resampler-mac-testflight"
rm -rf "$WORK"
mkdir -p "$WORK/private_keys"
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

need_assets() {
    cat <<'EOF'
There is no App Store Connect app record for com.blamsoft.ResamplerMac. This workflow does not create one. Do not set pricing, do not submit for review, and do not revoke existing certificates.

App Store Connect app
  Name: Resampler Bitcrusher Mac
  Platform: macOS
  Bundle ID: com.blamsoft.ResamplerMac
  SKU: resampler-bitcrusher-mac
  Primary locale: en-US

Bundle IDs (Certificates, Identifiers & Profiles), platform macOS
  com.blamsoft.ResamplerMac
    Name: Resampler Bitcrusher Mac
  com.blamsoft.ResamplerMac.AppExtension
    Name: Resampler Bitcrusher Mac Extension

Profiles, if automatic signing still cannot create them
  Name: Resampler Mac App Store
    Type: Mac App Store
    Bundle ID: com.blamsoft.ResamplerMac
    Certificate: Apple Distribution
    Secret: MAC_APP_PROFILE_BASE64 (base64 of the .mobileprovision)
  Name: Resampler Mac Extension App Store
    Type: Mac App Store
    Bundle ID: com.blamsoft.ResamplerMac.AppExtension
    Certificate: Apple Distribution
    Secret: MAC_EXT_PROFILE_BASE64 (base64 of the .mobileprovision)

Use the same Apple Distribution certificate as iOS. If that certificate's private key is not already available to Xcode cloud signing, also set IOS_DIST_P12_BASE64 and IOS_DIST_P12_PASSWORD. The embedded framework com.blamsoft.ResamplerMac.Framework is signed with that certificate and does not need its own profile.
EOF
}

echo "Checking Mac bundle IDs and app record"
set +e
python3 "$ROOT/scripts/asc_api.py" mac-prereq
prereq_status=$?
set -e
if [ "$prereq_status" -ne 0 ]; then
    need_assets
    exit 1
fi

TEAM="$(python3 "$ROOT/scripts/asc_api.py" team-id)"
echo "Team ID: $TEAM"

archive_and_upload() {
    local style="$1"
    local archive="$WORK/ResamplerMac.xcarchive"
    rm -rf "$archive"
    local -a sign_settings
    if [ "$style" = "manual" ]; then
        sign_settings=(CODE_SIGN_STYLE=Manual "CODE_SIGN_IDENTITY=Apple Distribution" DEVELOPMENT_TEAM="$TEAM")
    else
        sign_settings=(CODE_SIGN_STYLE=Automatic DEVELOPMENT_TEAM="$TEAM")
    fi

    set +e
    xcodebuild \
        -project "$ROOT/Resampler/AudioUnit/Resampler.xcodeproj" \
        -scheme ResamplerMac \
        -configuration Release \
        -destination "generic/platform=macOS" \
        -archivePath "$archive" \
        -allowProvisioningUpdates \
        -authenticationKeyPath "$ASC_KEY_PATH" \
        -authenticationKeyID "$ASC_KEY_ID" \
        -authenticationKeyIssuerID "$ASC_ISSUER_ID" \
        archive \
        "${sign_settings[@]}" \
        >"$WORK/xcodebuild.log" 2>&1
    local archive_status=$?
    set -e
    if [ "$archive_status" -ne 0 ]; then
        echo "archive failed ($style)"
        fail_logs
        return "$archive_status"
    fi

    local plist="$WORK/ExportOptions.plist"
    if [ "$style" = "manual" ]; then
        cat >"$plist" <<EOF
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
    else
        cat >"$plist" <<EOF
<?xml version="1.0" encoding="UTF-8"?>
<!DOCTYPE plist PUBLIC "-//Apple//DTD PLIST 1.0//EN" "http://www.apple.com/DTDs/PropertyList-1.0.dtd">
<plist version="1.0">
<dict>
  <key>method</key>
  <string>app-store-connect</string>
  <key>destination</key>
  <string>upload</string>
  <key>signingStyle</key>
  <string>automatic</string>
  <key>teamID</key>
  <string>${TEAM}</string>
  <key>uploadSymbols</key>
  <true/>
  <key>manageAppVersionAndBuildNumber</key>
  <false/>
</dict>
</plist>
EOF
    fi

    set +e
    xcodebuild \
        -exportArchive \
        -archivePath "$archive" \
        -exportPath "$WORK/export" \
        -exportOptionsPlist "$plist" \
        -allowProvisioningUpdates \
        -authenticationKeyPath "$ASC_KEY_PATH" \
        -authenticationKeyID "$ASC_KEY_ID" \
        -authenticationKeyIssuerID "$ASC_ISSUER_ID" \
        >>"$WORK/xcodebuild.log" 2>&1
    local export_status=$?
    set -e
    if [ "$export_status" -ne 0 ]; then
        echo "export/upload failed ($style)"
        fail_logs
        return "$export_status"
    fi
    echo "uploaded ($style)"
}

install_manual_signing() {
    local dir="$1"
    local kc="$WORK/build.keychain"
    local pass kcpass
    pass="$(cat "$dir/p12-password")"
    kcpass="$(openssl rand -hex 16)"
    security create-keychain -p "$kcpass" "$kc"
    security default-keychain -s "$kc"
    security unlock-keychain -p "$kcpass" "$kc"
    security set-keychain-settings -lut 3600 "$kc"
    security import "$dir/dist.p12" -k "$kc" -P "$pass" -T /usr/bin/codesign -T /usr/bin/security >/dev/null
    security set-key-partition-list -S apple-tool:,apple:,codesign: -s -k "$kcpass" "$kc" >/dev/null
    local profiles="$HOME/Library/MobileDevice/Provisioning Profiles"
    mkdir -p "$profiles"
    for prov in "$dir/app.mobileprovision" "$dir/extension.mobileprovision"; do
        local decoded="$WORK/profile.plist"
        security cms -D -i "$prov" >"$decoded"
        local uuid
        uuid="$(/usr/libexec/PlistBuddy -c 'Print UUID' "$decoded")"
        cp "$prov" "$profiles/$uuid.mobileprovision"
        echo "installed profile $uuid"
    done
}

if archive_and_upload automatic; then
    echo "Mac TestFlight upload succeeded with automatic signing"
    exit 0
fi

echo "Automatic signing did not upload. Trying an Apple Distribution certificate and Mac App Store profiles."
SIGN_DIR="$WORK/signing"
set +e
python3 "$ROOT/scripts/asc_api.py" ensure-distribution "$SIGN_DIR"
ensure_status=$?
set -e
if [ "$ensure_status" -ne 0 ]; then
    need_assets
    exit 1
fi
CERT_ID="$(cat "$SIGN_DIR/certificate-id")"
set +e
python3 "$ROOT/scripts/asc_api.py" write-mac-profiles "$SIGN_DIR" "$CERT_ID"
profile_status=$?
set -e
if [ "$profile_status" -ne 0 ]; then
    need_assets
    exit 1
fi
install_manual_signing "$SIGN_DIR"
if archive_and_upload manual; then
    echo "Mac TestFlight upload succeeded with the certificate created for this run"
    exit 0
fi
need_assets
exit 1
