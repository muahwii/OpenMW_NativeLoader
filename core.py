
def export_load_order(cfg_path: Path, out_path: Path) -> int:
    if not cfg_path.is_file(): return 0
    plugs = [ln.strip().split("=", 1)[1].strip() for ln in cfg_path.read_text(encoding="utf-8-sig", errors="replace").splitlines() if ln.strip().lower().startswith("content=")]
    out_path.write_text("\n".join(plugs) + ("\n" if plugs else ""), encoding="utf-8", newline="\n")
    return len(plugs)

def import_load_order(cfg_path: Path, preset_path: Path) -> Optional[str]:
    if not cfg_path.is_file() or not preset_path.is_file(): return None
    wanted = [ln.strip() for ln in preset_path.read_text(encoding="utf-8-sig", errors="replace").splitlines() if ln.strip() and not ln.strip().startswith("#")]
    if not wanted: return None
    bak = create_timestamped_backup(cfg_path)
    other = [ln for ln in cfg_path.read_text(encoding="utf-8-sig", errors="replace").splitlines() if not ln.strip().lower().startswith(("content=", "#content="))]
    merged = other + [f"content={p}" for p in wanted]
    cfg_path.write_text("\n".join(merged) + "\n", encoding="utf-8", newline="\n")
    return f"Imported {len(wanted)} plugins into {cfg_path.name} (backup: {bak.name if bak else 'none'})"
