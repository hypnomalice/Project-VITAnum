"""Allow only the native executable, metadata and approved Vita shell artwork."""

CORE_MEMBERS = {"eboot.bin", "sce_sys/param.sfo"}
ART_MEMBERS = {
    "sce_sys/icon0.png", "sce_sys/pic0.png",
    "sce_sys/livearea/contents/bg0.png",
    "sce_sys/livearea/contents/startup.png",
    "sce_sys/livearea/contents/template.xml",
}


def validate_members(archive):
    members = [info for info in archive.infolist() if not info.is_dir()]
    names = {info.filename for info in members}
    if len(names) != len(members) or names not in (CORE_MEMBERS, CORE_MEMBERS | ART_MEMBERS):
        raise ValueError("VPK must contain only native code, metadata and the complete approved shell artwork")
    if any(info.file_size > 64 * 1024 * 1024 for info in members):
        raise ValueError("Unexpected package member size")
    return members
