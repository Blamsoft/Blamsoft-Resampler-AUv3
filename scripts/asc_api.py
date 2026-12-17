#!/usr/bin/env python3
"""App Store Connect helpers for the TestFlight workflow.

Reads ASC_KEY_ID, ASC_ISSUER_ID, and ASC_KEY_PATH from the environment.
Never prints the private key, the token, or certificate/profile bytes.
"""

import base64
import json
import os
import subprocess
import sys
import time
import urllib.error
import urllib.request

API = "https://api.appstoreconnect.apple.com"


def b64url(raw):
    return base64.urlsafe_b64encode(raw).rstrip(b"=")


def der_ecdsa_to_raw(sig):
    if sig[0] != 0x30:
        raise SystemExit("openssl signature was not DER")
    i = 2

    def read_int(buf, i):
        if buf[i] != 0x02:
            raise SystemExit("openssl signature was not DER")
        ln = buf[i + 1]
        i += 2
        if ln & 0x80:
            n = ln & 0x7F
            ln = int.from_bytes(buf[i : i + n], "big")
            i += n
        val = buf[i : i + ln]
        return val, i + ln

    r, i = read_int(sig, i)
    s, i = read_int(sig, i)
    return r[-32:].rjust(32, b"\x00") + s[-32:].rjust(32, b"\x00")


def make_jwt():
    key_id = os.environ["ASC_KEY_ID"]
    issuer = os.environ["ASC_ISSUER_ID"]
    key_path = os.environ["ASC_KEY_PATH"]
    header = b64url(
        json.dumps({"alg": "ES256", "kid": key_id, "typ": "JWT"}, separators=(",", ":")).encode()
    )
    now = int(time.time())
    payload = b64url(
        json.dumps(
            {"iss": issuer, "iat": now, "exp": now + 600, "aud": "appstoreconnect-v1"},
            separators=(",", ":"),
        ).encode()
    )
    signing_input = header + b"." + payload
    der = subprocess.check_output(
        ["openssl", "dgst", "-sha256", "-sign", key_path], input=signing_input
    )
    return (signing_input + b"." + b64url(der_ecdsa_to_raw(der))).decode()


def request(method, path, body=None, accept="application/json"):
    token = make_jwt()
    data = None if body is None else json.dumps(body).encode()
    req = urllib.request.Request(API + path, data=data, method=method)
    req.add_header("Authorization", "Bearer " + token)
    req.add_header("Accept", accept)
    if data is not None:
        req.add_header("Content-Type", "application/json")
    try:
        with urllib.request.urlopen(req) as resp:
            raw = resp.read()
            return resp.status, raw
    except urllib.error.HTTPError as err:
        raw = err.read()
        return err.code, raw


def team_id():
    status, raw = request("GET", "/v1/bundleIds?filter[identifier]=com.blamsoft.Resampler&limit=1")
    if status != 200:
        sys.stderr.write("bundle id lookup failed: HTTP %s\n" % status)
        return 1
    data = json.loads(raw.decode())
    items = data.get("data") or []
    if not items:
        sys.stderr.write("bundle id com.blamsoft.Resampler was not returned\n")
        return 1
    seed = (items[0].get("attributes") or {}).get("seedId")
    if not seed:
        sys.stderr.write("bundle id response had no seedId\n")
        return 1
    sys.stdout.write(seed + "\n")
    return 0


def list_distribution_certs():
    status, raw = request("GET", "/v1/certificates?filter[certificateType]=DISTRIBUTION&limit=10")
    if status != 200:
        return status, []
    data = json.loads(raw.decode())
    return status, data.get("data") or []


def ensure_distribution(out_dir):
    """Create an Apple Distribution certificate this run can sign with.

    Writes cert.cer, dist.p12, and p12-password into out_dir. Does not revoke
    anything. A certificate left from an earlier run is not reusable here,
    because its private key never left that runner. Exits 3 on HTTP 403.
    """
    status, certs = list_distribution_certs()
    if status == 403:
        sys.stderr.write("certificate list forbidden: HTTP 403\n")
        return 3
    if status != 200:
        sys.stderr.write("certificate list failed: HTTP %s\n" % status)
        return 1
    if certs:
        sys.stderr.write(
            "Apple Distribution certificates already on the team: %s\n"
            % ", ".join(item.get("id", "") for item in certs)
        )

    os.makedirs(out_dir, exist_ok=True)
    key_path = os.path.join(out_dir, "dist.key")
    csr_path = os.path.join(out_dir, "dist.csr")
    subprocess.check_call(
        ["openssl", "req", "-new", "-newkey", "rsa:2048", "-nodes",
         "-keyout", key_path, "-out", csr_path,
         "-subj", "/CN=Blamsoft Resampler Distribution"],
        stdout=subprocess.DEVNULL,
        stderr=subprocess.DEVNULL,
    )
    csr = open(csr_path, "r").read()
    status, raw = request(
        "POST",
        "/v1/certificates",
        {
            "data": {
                "type": "certificates",
                "attributes": {"certificateType": "DISTRIBUTION", "csrContent": csr},
            }
        },
    )
    if status == 403:
        sys.stderr.write("certificate create forbidden: HTTP 403\n")
        return 3
    if status not in (200, 201):
        sys.stderr.write("certificate create failed: HTTP %s\n" % status)
        return 1
    created = json.loads(raw.decode())["data"]
    cert_b64 = created["attributes"]["certificateContent"]
    cer_path = os.path.join(out_dir, "dist.cer")
    open(cer_path, "wb").write(base64.b64decode(cert_b64))
    pem_path = os.path.join(out_dir, "dist.pem")
    subprocess.check_call(
        ["openssl", "x509", "-inform", "DER", "-in", cer_path, "-out", pem_path],
        stdout=subprocess.DEVNULL,
        stderr=subprocess.DEVNULL,
    )
    password = base64.urlsafe_b64encode(os.urandom(18)).decode()
    p12_path = os.path.join(out_dir, "dist.p12")
    # -legacy so macOS `security import` can read the PKCS#12 MAC.
    subprocess.check_call(
        ["openssl", "pkcs12", "-export", "-legacy", "-inkey", key_path, "-in", pem_path,
         "-out", p12_path, "-passout", "pass:" + password],
        stdout=subprocess.DEVNULL,
        stderr=subprocess.DEVNULL,
    )
    open(os.path.join(out_dir, "p12-password"), "w").write(password)
    open(os.path.join(out_dir, "certificate-id"), "w").write(created["id"])
    sys.stdout.write(created["id"] + "\n")
    return 0


def bundle_resource_id(identifier):
    status, raw = request(
        "GET", "/v1/bundleIds?filter[identifier]=%s&limit=1" % identifier
    )
    if status == 403:
        return 403, None
    if status != 200:
        sys.stderr.write("bundle id lookup failed for %s: HTTP %s\n" % (identifier, status))
        return status, None
    items = json.loads(raw.decode()).get("data") or []
    if not items:
        sys.stderr.write("bundle id %s was not found\n" % identifier)
        return 404, None
    return 200, items[0]["id"]


def write_profiles(out_dir, cert_id):
    """Create App Store profiles for the app and the AUv3 extension."""
    specs = [
        ("com.blamsoft.Resampler", "Resampler App Store", "app.mobileprovision"),
        (
            "com.blamsoft.Resampler.AppExtension",
            "Resampler Extension App Store",
            "extension.mobileprovision",
        ),
    ]
    os.makedirs(out_dir, exist_ok=True)
    for identifier, name, filename in specs:
        status, bid = bundle_resource_id(identifier)
        if status == 403:
            sys.stderr.write("profile create forbidden: HTTP 403\n")
            return 3
        if bid is None:
            return 1
        status, raw = request(
            "POST",
            "/v1/profiles",
            {
                "data": {
                    "type": "profiles",
                    "attributes": {"name": name, "profileType": "IOS_APP_STORE"},
                    "relationships": {
                        "bundleId": {"data": {"type": "bundleIds", "id": bid}},
                        "certificates": {
                            "data": [{"type": "certificates", "id": cert_id}]
                        },
                    },
                }
            },
        )
        if status == 403:
            sys.stderr.write("profile create forbidden: HTTP 403\n")
            return 3
        if status not in (200, 201):
            sys.stderr.write("profile create failed for %s: HTTP %s\n" % (identifier, status))
            return 1
        content = json.loads(raw.decode())["data"]["attributes"]["profileContent"]
        open(os.path.join(out_dir, filename), "wb").write(base64.b64decode(content))
        sys.stderr.write("created App Store profile for %s\n" % identifier)
    return 0


def ensure_bundle_id(identifier, name, platform):
    status, bid = bundle_resource_id(identifier)
    if status == 200:
        return 200, bid
    if status == 403:
        return 403, None
    if status not in (404, 200):
        return status, None
    status, raw = request(
        "POST",
        "/v1/bundleIds",
        {
            "data": {
                "type": "bundleIds",
                "attributes": {
                    "identifier": identifier,
                    "name": name,
                    "platform": platform,
                },
            }
        },
    )
    if status == 403:
        sys.stderr.write("bundle id create forbidden for %s: HTTP 403\n" % identifier)
        return 403, None
    if status == 409:
        status, bid = bundle_resource_id(identifier)
        return status, bid
    if status not in (200, 201):
        sys.stderr.write("bundle id create failed for %s: HTTP %s\n" % (identifier, status))
        return status, None
    return 200, json.loads(raw.decode())["data"]["id"]


def mac_prereq():
    """Create the Mac bundle IDs and app record when the key is allowed to."""
    specs = [
        ("com.blamsoft.ResamplerMac", "Resampler Bitcrusher Mac"),
        ("com.blamsoft.ResamplerMac.AppExtension", "Resampler Bitcrusher Mac Extension"),
    ]
    app_bundle = None
    for identifier, name in specs:
        status, bid = ensure_bundle_id(identifier, name, "MAC_OS")
        if status == 403:
            return 3
        if bid is None:
            return 1
        if identifier == "com.blamsoft.ResamplerMac":
            app_bundle = bid
        sys.stderr.write("macOS bundle id ready: %s\n" % identifier)

    status, raw = request("GET", "/v1/apps?filter[bundleId]=com.blamsoft.ResamplerMac&limit=1")
    if status == 403:
        sys.stderr.write("app lookup forbidden: HTTP 403\n")
        return 3
    if status == 200:
        items = json.loads(raw.decode()).get("data") or []
        if items:
            sys.stderr.write("Mac app record already exists\n")
            return 0
    status, raw = request(
        "POST",
        "/v1/apps",
        {
            "data": {
                "type": "apps",
                "attributes": {
                    "sku": "resampler-bitcrusher-mac",
                    "primaryLocale": "en-US",
                    "name": "Resampler Bitcrusher Mac",
                },
                "relationships": {
                    "bundleId": {"data": {"type": "bundleIds", "id": app_bundle}}
                },
            }
        },
    )
    if status == 403:
        sys.stderr.write("app record create forbidden: HTTP 403\n")
        return 3
    if status == 409:
        sys.stderr.write("Mac app record already exists\n")
        return 0
    if status not in (200, 201):
        sys.stderr.write("app record create failed: HTTP %s\n" % status)
        return 1
    sys.stderr.write("created Mac app record\n")
    return 0


def write_mac_profiles(out_dir, cert_id):
    specs = [
        ("com.blamsoft.ResamplerMac", "Resampler Mac App Store", "app.mobileprovision"),
        (
            "com.blamsoft.ResamplerMac.AppExtension",
            "Resampler Mac Extension App Store",
            "extension.mobileprovision",
        ),
    ]
    os.makedirs(out_dir, exist_ok=True)
    for identifier, name, filename in specs:
        status, bid = bundle_resource_id(identifier)
        if status == 403:
            sys.stderr.write("profile create forbidden: HTTP 403\n")
            return 3
        if bid is None:
            return 1
        status, raw = request(
            "POST",
            "/v1/profiles",
            {
                "data": {
                    "type": "profiles",
                    "attributes": {"name": name, "profileType": "MAC_APP_STORE"},
                    "relationships": {
                        "bundleId": {"data": {"type": "bundleIds", "id": bid}},
                        "certificates": {
                            "data": [{"type": "certificates", "id": cert_id}]
                        },
                    },
                }
            },
        )
        if status == 403:
            sys.stderr.write("profile create forbidden: HTTP 403\n")
            return 3
        if status not in (200, 201):
            sys.stderr.write("profile create failed for %s: HTTP %s\n" % (identifier, status))
            return 1
        content = json.loads(raw.decode())["data"]["attributes"]["profileContent"]
        open(os.path.join(out_dir, filename), "wb").write(base64.b64decode(content))
        sys.stderr.write("created Mac App Store profile for %s\n" % identifier)
    return 0


def main(argv):
    cmd = argv[1] if len(argv) > 1 else ""
    if cmd == "team-id":
        return team_id()
    if cmd == "ensure-distribution":
        return ensure_distribution(argv[2])
    if cmd == "write-profiles":
        return write_profiles(argv[2], argv[3])
    if cmd == "mac-prereq":
        return mac_prereq()
    if cmd == "write-mac-profiles":
        return write_mac_profiles(argv[2], argv[3])
    sys.stderr.write(
        "usage: asc_api.py team-id | ensure-distribution DIR | write-profiles DIR CERT_ID | mac-prereq | write-mac-profiles DIR CERT_ID\n"
    )
    return 1


if __name__ == "__main__":
    sys.exit(main(sys.argv))
