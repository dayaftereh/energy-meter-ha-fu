"""Manual configuration flow for an Energy Meter RP2040/W5500 gateway.

The flow verifies the existing API and binds entries to MAC, never to an IP.
Network discovery via Zeroconf is a separate firmware/integration milestone.
"""

from __future__ import annotations

import asyncio
from typing import Any

import aiohttp
import voluptuous as vol

from homeassistant import config_entries
from homeassistant.helpers.aiohttp_client import async_get_clientsession

from .const import CONF_HOST, CONF_MAC, DOMAIN
from .discovery import InvalidGateway, identify_gateway, normalize_address

TIMEOUT_SECONDS = 7


class EnergyMeterConfigFlow(config_entries.ConfigFlow, domain=DOMAIN):
    """Guide the user through secure local gateway identification."""

    VERSION = 1

    async def async_step_user(
        self, user_input: dict[str, Any] | None = None
    ) -> config_entries.ConfigFlowResult:
        """Verify the gateway API and create the config entry."""
        errors: dict[str, str] = {}
        if user_input is not None:
            try:
                base = normalize_address(user_input[CONF_HOST])
            except (TypeError, ValueError):
                errors[CONF_HOST] = "invalid_host"
            else:
                try:
                    session = async_get_clientsession(self.hass)
                    async with asyncio.timeout(TIMEOUT_SECONDS):
                        info = await self._fetch_json(session, base + "/api/v1/info")
                        network = await self._fetch_json(
                            session, base + "/api/v1/network"
                        )
                    mac = identify_gateway(info, network)
                except (aiohttp.ClientError, OSError, asyncio.TimeoutError):
                    errors["base"] = "cannot_connect"
                except (InvalidGateway, ValueError, TypeError):
                    errors["base"] = "invalid_device"
                else:
                    await self.async_set_unique_id(mac)
                    self._abort_if_unique_id_configured(
                        updates={CONF_HOST: base, CONF_MAC: mac}
                    )
                    return self.async_create_entry(
                        title=f"Energy Meter {mac.upper()}",
                        data={CONF_HOST: base, CONF_MAC: mac},
                    )

        return self.async_show_form(
            step_id="user",
            data_schema=vol.Schema(
                {vol.Required(CONF_HOST, default="energy-meter.local"): str}
            ),
            errors=errors,
        )

    @staticmethod
    async def _fetch_json(session: aiohttp.ClientSession, url: str) -> dict:
        """Fetch a single read-only JSON response; no redirects to the internet."""
        async with session.get(url, allow_redirects=False) as response:
            if response.status != 200:
                raise InvalidGateway(f"Unexpected HTTP status: {response.status}")
            content = await response.json(content_type="application/json")
            if not isinstance(content, dict):
                raise InvalidGateway("Invalid gateway JSON structure")
            return content
