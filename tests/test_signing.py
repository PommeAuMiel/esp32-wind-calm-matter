# SPDX-License-Identifier: MIT
"""Opt-in app signing for the OTA profile: configuration and layout guards."""
import hashlib
from pathlib import Path
import sys
import tempfile
import unittest
from unittest.mock import patch

ROOT = Path(__file__).resolve().parents[1]
sys.path.insert(0, str(ROOT / "tools"))
sys.path.insert(0, str(ROOT / "tests"))
import thread_ota  # noqa: E402
from test_ha_ota import esp_image, signed_image  # noqa: E402


class SigningTests(unittest.TestCase):
    def test_fragment_enables_verification_without_hardware_secure_boot(self):
        fragment = thread_ota.signing_fragment(Path("/k/private/signing.pem"))
        for name in thread_ota.SIGNING_SETTINGS:
            self.assertIn("CONFIG_" + name + "=y\n", fragment)
        self.assertIn('CONFIG_SECURE_BOOT_SIGNING_KEY="/k/private/signing.pem"', fragment)
        config = dict(line.split("=", 1) for line in fragment.splitlines())
        for forbidden in ("CONFIG_SECURE_BOOT", "CONFIG_SECURE_BOOT_V2_ENABLED", "CONFIG_SECURE_FLASH_ENC_ENABLED",
                          "CONFIG_BOOTLOADER_APP_ANTI_ROLLBACK", "CONFIG_SECURE_SIGNED_ON_BOOT_NO_SECURE_BOOT"):
            self.assertNotIn(forbidden, config)  # No eFuse burned, bootloader unchanged.
        self.assertTrue(thread_ota.image_is_signed(config))
        del config["CONFIG_SECURE_SIGNED_ON_UPDATE_NO_SECURE_BOOT"]
        self.assertFalse(thread_ota.image_is_signed(config))

    def test_key_must_live_in_private_tree(self):
        with tempfile.TemporaryDirectory() as directory:
            outside = Path(directory) / "key.pem"; outside.write_text("x")
            with self.assertRaises(ValueError):
                thread_ota.resolve_signing_key(str(outside))
        with tempfile.TemporaryDirectory() as directory, patch.object(thread_ota, "ROOT", Path(directory)):
            key = Path(directory) / "private/keys/signing.pem"; key.parent.mkdir(parents=True); key.write_text("x")
            self.assertEqual(thread_ota.resolve_signing_key("private/keys/signing.pem"), key.resolve())
            with self.assertRaises(ValueError):
                thread_ota.resolve_signing_key("private/keys/missing.pem")
            with self.assertRaises(ValueError):
                thread_ota.resolve_signing_key("private/../key.pem")
        self.assertIsNone(thread_ota.resolve_signing_key(None))

    def test_signature_sector_layout(self):
        payload = signed_image()
        self.assertEqual(thread_ota.signature_sector(payload)[0], 0xE7)
        for bad in (esp_image(), payload[:-1], signed_image(magic=1), signed_image(digest=b"\0" * 32)):
            with self.assertRaises(ValueError):
                thread_ota.signature_sector(bad)

    def test_signing_requirement_is_declared_and_adopted_from_40007(self):
        self.assertEqual(thread_ota.signing_required_from(), 40007)
        with patch.dict("os.environ", {"WINDCALM_UNSIGNED_COMPILE_CHECK": "1"}):
            self.assertTrue(thread_ota.unsigned_compile_check())
        with patch.dict("os.environ", {"WINDCALM_UNSIGNED_COMPILE_CHECK": "0"}):
            self.assertFalse(thread_ota.unsigned_compile_check())
        with tempfile.TemporaryDirectory() as directory, patch.object(thread_ota, "PROJECT", Path(directory)):
            (Path(directory) / "version.cmake").write_text("set(PROJECT_VER_NUMBER 40008)\n")
            with self.assertRaises(ValueError):
                thread_ota.signing_required_from()
            (Path(directory) / "version.cmake").write_text("set(SIGNED_IMAGES_FROM 40008)\n")
            self.assertEqual(thread_ota.signing_required_from(), 40008)


if __name__ == "__main__":
    unittest.main()
