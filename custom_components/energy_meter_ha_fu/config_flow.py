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
from homeassistant.helpers.service_info.zeroconf import ZeroconfServiceInfo
from homeassistant.helpers.aiohttp_client import async_get_clientsession

from .const import CONF_HOST, CONF_MAC, DOMAIN
from .discovery import InvalidGateway, identify_gateway, normalize_address

TIMEOUT_SECONDS = 7


class EnergyMeterConfigFlow(config_entries.ConfigFlow, domain=DOMAIN):
    """Guide the user through secure local gateway identification."""

    VERSION = 1

    async def async_step_zeroconf(
        self, discovery_info: ZeroconfServiceInfo
    ) -> config_entries.ConfigFlowResult:
        """Discover an advertised gateway and ask the user to confirm it.

        The live device API is authoritative; unauthenticated TXT properties
        or mDNS instance names must never identify the hardware by themselves.
        """
        try:
            base = normalize_address(
                f"http://{discovery_info.host}:{discovery_info.port}"
            )
            session = async_get_clientsession(self.hass)
            async with asyncio.timeout(TIMEOUT_SECONDS):
                info = await self._fetch_json(session, base + "/api/v1/info")
                network = await self._fetch_json(
                    session, base + "/api/v1/network"
                )
            mac = identify_gateway(info, network)
        except (aiohttp.ClientError, OSError, asyncio.TimeoutError,
                InvalidGateway, TypeError, ValueError):
            return self.async_abort(reason="cannot_connect")

        await self.async_set_unique_id(mac)
        self._abort_if_unique_id_configured(
            updates={CONF_HOST: base, CONF_MAC: mac}
        )
        self._discovered = {CONF_HOST: base, CONF_MAC: mac}
        self.context["title_placeholders"] = {"name": f"Energy Meter {mac.upper()}"}
        return await self.async_step_zeroconf_confirm()

    async def async_step_zeroconf_confirm(
        self, user_input: dict[str, Any] | None = None
    ) -> config_entries.ConfigFlowResult:
        """Only create a discovered entry after explicit user approval."""
        if user_input is not None:
            data = self._discovered
            return self.async_create_entry(
                title=f"Energy Meter {data[CONF_MAC].upper()}",
                data=data,
            )
        return self.async_show_form(
            step_id="zeroconf_confirm",
            data_schema=vol.Schema({}),
            description_placeholders={"name": f"Energy Meter {self._discovered[CONF_MAC].upper()}"},
        )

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
