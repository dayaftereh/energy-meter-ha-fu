"""UI contracts for safe per-meter editing and consistent action layout."""
from pathlib import Path
import unittest

SRC=(Path(__file__).resolve().parents[1]/"src/main.cpp").read_text("utf-8")
WEB=SRC.split('R"html(',1)[1].split(')html"',1)[0]

class HmiManagement(unittest.TestCase):
    def test_device_name_is_bytes_not_nine_characters(self):
        self.assertIn('maxlength="39"',WEB)
        self.assertIn("new TextEncoder().encode(name).length>=40",WEB)
        self.assertIn("configHelp:'Name: 1–39 UTF-8-Bytes",WEB)
        self.assertNotIn('maxlength="9"',WEB)

    def test_existing_delete_confirmation(self):
        self.assertIn('id="delete-modal"',WEB)
        self.assertIn("function askDelete(name,id)",WEB)
        self.assertIn("if(!await askDelete(name,id))return",WEB)
        self.assertIn("if(e.key==='Escape'",WEB)
        self.assertIn("modal-confirm",WEB)

    def test_per_row_save_only_after_changes(self):
        self.assertIn('class="save" disabled',WEB)
        self.assertIn("row.dataset.original=JSON.stringify(rowInputs(row))",WEB)
        self.assertIn("row.querySelector('.save').disabled=!rowDirty(row)",WEB)
        self.assertIn("op=['update',slot,id,type,name]",WEB)
        self.assertIn("saveRow:'Zeile speichern'",WEB)

    def test_refresh_not_silent_when_unsaved(self):
        self.assertIn('id="cfg-refresh"',WEB)
        self.assertIn("if(anyConfigDirty()&&!confirm(t('configReloadConfirm')))return",WEB)
        self.assertIn("const c=await getJSON('/api/v1/config')",WEB)
        self.assertIn("renderSettings(c)",WEB)

    def test_consistent_actions_right(self):
        self.assertIn('.settings-actions{justify-content:flex-end',WEB)
        self.assertIn('.manage-table .buttons{justify-content:flex-end',WEB)
        self.assertIn('.modal .buttons{justify-content:flex-end',WEB)
        self.assertIn('class="primary-action" data-i18n="add"',WEB)
        self.assertIn('id="net-reset"',WEB)
        self.assertIn('id="net-save"',WEB)

    def test_ota_ui_and_measurements_preserved(self):
        self.assertIn('id="firmware-card"',WEB)
        self.assertIn('id="fw-upload"',WEB)
        self.assertIn('id="panel-meters"',WEB)
        self.assertIn('EM-HA-FU-1.3.11-ota',SRC)

if __name__=="__main__":
    unittest.main()
