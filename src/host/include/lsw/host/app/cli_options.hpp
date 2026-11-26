#pragma once

#include "lsw/host/provision/debloat/debloat_level.hpp"

#include <QString>
#include <QStringList>

namespace lsw::host::app {
struct CliOptions {
    bool accept_license = false;
    QString iso_path;
    QString edition_label;
    QString language_label;
    QString user_name;
    QString user_password;
    QString computer_name;
    int cpu_cores = -1;
    int memory_mib = -1;
    int disk_gib = -1;
    QString launch_app_id;
    QString activation_token;

    QStringList files;

    bool reinstall = false;

    QString screenshot_dir;

    // How much of the Windows image to remove while preparing it. "none"
    // keeps everything exactly as Microsoft ships it.
    provision::debloat::DebloatLevel debloat =
        provision::debloat::DebloatLevel::Sane;
    provision::debloat::DebloatLevel debloat_level =
        provision::debloat::DebloatLevel::Sane;
    provision::debloat::DebloatLevel trim =
        provision::debloat::DebloatLevel::Sane;
    provision::debloat::DebloatLevel trim_level =
        provision::debloat::DebloatLevel::Sane;
    provision::debloat::DebloatLevel trim_iso =
        provision::debloat::DebloatLevel::Sane;

    bool debloat_set = false;
    bool trim_set = false;
    bool trim_iso_set = false;
    bool image_already_trimmed = false;
    bool iso_prepared = false;

    // System disk bus. "nvme" (default, in-box Windows driver) or "virtio-blk"
    // (requires virtio-win storage drivers during install).
    QString disk_bus = QStringLiteral("nvme");

    [[nodiscard]] bool unattended() const noexcept {
        return accept_license || !iso_path.isEmpty() || !edition_label.isEmpty()
            || !user_name.isEmpty() || !user_password.isEmpty()
            || !computer_name.isEmpty() || cpu_cores > 0
            || memory_mib > 0 || disk_gib > 0 || debloat_set || trim_set
            || trim_iso_set || image_already_trimmed || iso_prepared;
    }
};

}
