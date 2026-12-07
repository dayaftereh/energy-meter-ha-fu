"""Pure-Python API validation and identity helpers.

No Home Assistant imports: these are exercised by offline contract tests.
A gateway identity MUST NOT be based on the DHCP IP address.
"""

from __future__ import annotations

import ipaddress
import re
from urllib.parse import urlsplit


class InvalidGateway(ValueError):
    """Unexpected response from a non-HA-FU HTTP device."""


_MAC_RE = re.compile(r"^(?:[0-9a-f]{2}:){5}[0-9a-f]{2}$", re.IGNORECASE)


def normalize_address(host: str) -> str:
    """Accept an IP/hostname, or a full http://host[:port] URL."""
    if not isinstance(host, str) or not host.strip():
        raise ValueError("Host is required")
    text = host.strip()
    if any(char.isspace() for char in text):
        raise ValueError("Whitespace not permitted in host")
    if "://" not in text:
        text = "http://" + text
    parts = urlsplit(text)
    if parts.scheme != "http" or not parts.hostname or parts.username or parts.password:
        raise ValueError("Only plain http://host[:port] is supported on trusted LANs")
    if parts.path not in ("", "/") or parts.query or parts.fragment:
        raise ValueError("No path, query or fragment supported")
    try:
        port = parts.port
    except ValueError as exc:
        raise ValueError("Invalid port") from exc
    if port is not None and not 1 <= port <= 65535:
        raise ValueError("Invalid port")
    hostname = parts.hostname.lower()
    if "%" in hostname or hostname.endswith("."):
        raise ValueError("Invalid hostname")
    if ":" in hostname:
        ipaddress.IPv6Address(hostname)
        host_part = f"[{hostname}]"
    else:
        if not re.fullmatch(r"[a-z0-9][a-z0-9.-]*", hostname):
            raise ValueError("Invalid hostname")
        host_part = hostname
    suffix = f":{port}" if port and port != 80 else ""
    return f"http://{host_part}{suffix}"


def identify_gateway(info: dict, network: dict) -> str:
    """Validate device responses and return stable, MAC-based unique ID."""
    if not isinstance(info, dict) or info.get("api_version") != 1:
        raise InvalidGateway("Unexpected /api/v1/info response or version")
    if not isinstance(info.get("firmware"), str) or not info["firmware"].startswith("EM-HA-FU-"):
        raise InvalidGateway("Firmware identity mismatch")
    if not isinstance(network, dict):
        raise InvalidGateway("Unexpected /api/v1/network response")
    mac = network.get("mac")
    if not isinstance(mac, str) or not _MAC_RE.fullmatch(mac):
        raise InvalidGateway("No valid stable MAC in /api/v1/network")
    return mac.lower()
