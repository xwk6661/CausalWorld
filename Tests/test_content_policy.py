from __future__ import annotations

from pathlib import Path

from Scripts.audit import audit_content_policy as policy


ROOT = Path(__file__).resolve().parents[1]


def test_content_policy_clean() -> None:
    assert policy.audit(ROOT / "Content") == []


def test_content_policy_rejects_bulk_third_party_and_duplicates(tmp_path: Path) -> None:
    content = tmp_path / "Content"
    (content / "UI" / "Widgets").mkdir(parents=True)
    (content / "_ThirdParty" / "Pack").mkdir(parents=True)
    (content / "UI" / "Widgets" / "WBP_Demo.uasset").write_bytes(b"")
    (content / "UI" / "Widgets" / "WBP_Dupe.uasset").write_bytes(b"")
    (content / "Gameplay" / "Core").mkdir(parents=True)
    (content / "Gameplay" / "Core" / "WBP_Dupe.uasset").write_bytes(b"")
    (content / "UI" / "stray.tmp").write_bytes(b"")
    (content / "_ThirdParty" / "Pack" / "T_Raw.uasset").write_bytes(b"")
    errors = "\n".join(policy.audit(content))
    assert "unregistered third-party root" in errors
    assert "duplicate asset name" in errors
    assert "unexpected non-asset file" in errors
    assert "asset outside allowed section" in errors
    assert "asset missing class prefix" not in errors


def test_content_policy_ignores_engine_generated_dirs(tmp_path: Path) -> None:
    content = tmp_path / "Content"
    (content / "Collections").mkdir(parents=True)
    (content / "Developers" / "User" / "Collections").mkdir(parents=True)
    assert policy.audit(content) == []
