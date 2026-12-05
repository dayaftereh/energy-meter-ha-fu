#!/usr/bin/env python3
"""Offline GitHub release selector tests; never contacts GitHub or hardware."""
import sys
import unittest
from github_release_update import parse_version, release_asset, compare_release

def fixture(tag="v1.4.0", asset_version="1.4.0", **options):
    asset = {
        "name": f"energy-meter-ha-fu-v{asset_version}-ota.ota",
        "browser_download_url": (
            "https://github.com/dayaftereh/energy-meter-ha-fu/releases/download/"
            f"{tag}/energy-meter-ha-fu-v{asset_version}-ota.ota"),
        "size": 181400,
        "digest": "sha256:" + "a" * 64
    }
    return {"tag_name": tag, "draft": False, "prerelease": False,
            "assets": [asset], "html_url": "https://github.com/dayaftereh/energy-meter-ha-fu/releases/tag/" + tag,
            **options}

class GitHubReleaseTests(unittest.TestCase):
    def test_newer(self):
        info = compare_release(fixture(), "1.3.4")
        self.assertTrue(info["update_available"])
        self.assertEqual(info["latest"], "v1.4.0")
    def test_equal(self):
        info = compare_release(fixture(), "v1.4.0")
        self.assertTrue(info["up_to_date"])
        self.assertFalse(info["update_available"])
    def test_old_release(self):
        info = compare_release(fixture(), "1.5.0")
        self.assertTrue(info["downgrade_blocked"])
    def test_numeric_version_order(self):
        self.assertGreater(parse_version("v1.10.0"),parse_version("1.9.9"))
    def test_no_prerelease(self):
        with self.assertRaises(ValueError): release_asset(fixture(prerelease=True))
    def test_no_draft(self):
        with self.assertRaises(ValueError): release_asset(fixture(draft=True))
    def test_reject_mismatch(self):
        with self.assertRaises(ValueError): release_asset(fixture(asset_version="1.4.1"))
    def test_reject_missing_asset(self):
        with self.assertRaises(ValueError): release_asset(fixture(assets=[]))
    def test_reject_duplicate_asset(self):
        f=fixture();f["assets"].append(f["assets"][0].copy())
        with self.assertRaises(ValueError): release_asset(f)
    def test_reject_wrong_host(self):
        f=fixture();f["assets"][0]["browser_download_url"]="https://example.com/signed.ota"
        with self.assertRaises(ValueError):release_asset(f)
    def test_reject_oversized(self):
        f=fixture();f["assets"][0]["size"]=9000000
        with self.assertRaises(ValueError):release_asset(f)
    def test_reject_invalid_version(self):
        with self.assertRaises(ValueError):parse_version("1.4.0-alpha")

if __name__=="__main__":
    unittest.main(verbosity=2)
