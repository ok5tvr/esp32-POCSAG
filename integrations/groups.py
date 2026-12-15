"""Sync /transmitters/{id} groups to an ESP32 on the trusted LAN."""
import base64
import json
import os
import re
from urllib.parse import urlencode, urlsplit
from urllib.request import build_opener, HTTPRedirectHandler, Request


class NoRedirect(HTTPRedirectHandler):
    def redirect_request(self, *args, **kwargs):
        return None


def names(record):
    if not isinstance(record, dict):
        raise ValueError("Expected transmitter detail")
    groups = record.get("groups", record.get("transmitterGroupNames"))
    if not isinstance(groups, list):
        raise ValueError("API did not supply groups")
    if any(not isinstance(g, str) or not re.fullmatch(r"[a-zA-Z0-9._-]+", g)
           for g in groups):
        raise ValueError("Unsupported group format")
    result = ", ".join(sorted(set(groups))) or "(none)"
    if len(result) > 256:
        raise ValueError("Group list too long")
    return result


def sync():
    env = os.environ
    call = env["DAPNET_CALL"].lower()
    base = env["DAPNET_API"].rstrip("/")
    if not re.fullmatch("[a-z0-9-]+", call) or urlsplit(base).scheme != "https":
        raise ValueError("Use HTTPS and the transmitter callsign")
    client = build_opener(NoRedirect())
    request = Request(base + "/transmitters/" + call, headers={"Accept": "application/json"})
    if env.get("DAPNET_USER"):
        login = (env["DAPNET_USER"] + ":" + env["DAPNET_PASSWORD"]).encode()
        request.add_header("Authorization", "Basic " + base64.b64encode(login).decode())
    with client.open(request, timeout=15) as response:
        groups = names(json.loads(response.read(65536)))
    body = urlencode(dict(call=call, kind="groups", text=groups)).encode()
    push = Request(env["PAGER_URL"], body, {"X-Pager-Key": env["PAGER_KEY"]})
    with client.open(push, timeout=10) as response:
        if response.status != 200:
            raise RuntimeError("Group sync failed")
    print(call, groups)


if __name__ == "__main__":
    sync()
