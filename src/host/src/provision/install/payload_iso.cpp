#include "lsw/host/provision/install/payload_iso.hpp"

#include "lsw/base/log.hpp"
#include "lsw/host/platform/tool_process.hpp"
#include "lsw/host/provision/install/iso_writer.hpp"

#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QProcess>
#include <QRegularExpression>
#include <QTemporaryDir>

namespace lsw::host::provision::install {

namespace {

bool set_error(QString* error_out, const QString& message) {
    LSW_ERROR("payload: {}", message.toStdString());
    if (error_out != nullptr) {
        *error_out = message;
    }
    return false;
}

}

bool PayloadIsoBuilder::stage_files(const PayloadInputs& in, const QString& staging_dir,
                                    QStringList* created_out, QString* error_out) {
    QStringList discard;
    QStringList& created = created_out != nullptr ? *created_out : discard;
    QDir dir{staging_dir};
    if (!dir.mkpath(".")) {
        return set_error(
            error_out,
            QStringLiteral("could not create the staging directory %1").arg(staging_dir));
    }

    const QString unattend_path = dir.filePath("autounattend.xml");
    QFile uf{unattend_path};
    const QByteArray unattend = in.autounattend_xml.toUtf8();
    if (!uf.open(QIODevice::WriteOnly | QIODevice::Truncate) ||
        uf.write(unattend) != unattend.size() || !uf.flush()) {
        return set_error(error_out, QStringLiteral("could not write the answer file to %1: %2")
                                        .arg(unattend_path, uf.errorString()));
    }
    uf.close();
    created << unattend_path;

    if (!in.bundle || !in.bundle->error.isEmpty()) {
        return set_error(error_out, in.bundle ? QStringLiteral("LSW's files for Windows could not be "
                                                               "put together: %1").arg(in.bundle->error)
                                              : QStringLiteral("no files for Windows to carry"));
    }
    const QDir update{dir.filePath(QStringLiteral("update"))};
    const auto write = [&](const QString& relative, const QByteArray& bytes) {
        const QString dest = update.filePath(relative);
        QFile file{dest};
        if (!QDir().mkpath(QFileInfo(dest).absolutePath()) || !file.open(QIODevice::WriteOnly | QIODevice::Truncate)
            || file.write(bytes) != bytes.size() || !file.flush()) {
            return set_error(error_out, QStringLiteral("could not write %1 into the payload: %2")
                                            .arg(relative, file.errorString()));
        }
        created << dest;
        return true;
    };
    for (const auto& file : in.bundle->files) {
        const QString relative =
            QString::fromStdString(services::GuestBundle::staged_path(file.guest_path)).replace(QLatin1Char('\\'), QLatin1Char('/'));
        if (!write(relative, file.bytes)) {
            return false;
        }
    }
    if (!write(QStringLiteral("manifest.txt"), QByteArray::fromStdString(in.bundle->manifest)) ||
        !write(QStringLiteral("shares.txt"), QByteArray::fromStdString(in.bundle->shares))) {
        return false;
    }

    if (in.disk_bus == QStringLiteral("virtio-blk")) {
        QString iso = in.virtio_win_iso;
        if (iso.isEmpty()) {
            const QStringList candidates = {
                QStringLiteral("/var/lib/libvirt/images/virtio-win-stable.iso"),
                QStringLiteral("/usr/share/virtio-win/virtio-win.iso"),
                QStringLiteral("/usr/share/virtio-win/virtio-win-stable.iso"),
            };
            for (const QString& c : candidates) {
                if (QFileInfo::exists(c)) {
                    iso = c;
                    break;
                }
            }
        }
        if (iso.isEmpty() || !QFileInfo::exists(iso)) {
            return set_error(error_out,
                             QStringLiteral("virtio-blk was selected, but no virtio-win ISO was found. "
                                            "Install virtio-win-stable or pass a virtio-win ISO."));
        }
        const QString driver_dst = dir.filePath(QStringLiteral("drivers/viostor/amd64/w11"));
        if (!QDir().mkpath(driver_dst)) {
            return set_error(error_out,
                             QStringLiteral("could not create %1 for virtio storage drivers")
                                 .arg(driver_dst));
        }
        // Extract only the viostor w11 amd64 driver files from virtio-win ISO.
        QString extract_err;
        const QStringList args = {QStringLiteral("e"), QStringLiteral("-y"), QStringLiteral("-bso0"),
                                  QStringLiteral("-bsp0"), iso,
                                  QStringLiteral("amd64/w11/viostor.inf"),
                                  QStringLiteral("amd64/w11/viostor.cat"),
                                  QStringLiteral("amd64/w11/viostor.sys"),
                                  QStringLiteral("amd64/w11/viostor.pdb"),
                                  QStringLiteral("-o") + driver_dst};
        bool ok = platform::run_tool(QStringLiteral("7z"), args, 120'000, nullptr, &extract_err);
        if (!ok) {
            ok = platform::run_tool(QStringLiteral("7zz"), args, 120'000, nullptr, &extract_err);
        }
        if (!ok) {
            return set_error(error_out,
                             QStringLiteral("could not extract viostor from %1: %2").arg(iso, extract_err));
        }
        if (!QFileInfo::exists(QDir(driver_dst).filePath(QStringLiteral("viostor.inf")))) {
            return set_error(error_out,
                             QStringLiteral("viostor.inf was not extracted from %1").arg(iso));
        }
        LSW_INFO("payload: staged virtio-blk storage driver from {}", iso.toStdString());
    }

    return true;
}

bool PayloadIsoBuilder::build(const PayloadInputs& in, QString* error_out) {
    QTemporaryDir staging;
    if (!staging.isValid()) {
        LSW_ERROR("could not create staging dir for payload ISO");
        if (error_out != nullptr) {
            *error_out = QStringLiteral("could not create a temporary directory to stage the "
                                        "payload in: %1")
                             .arg(staging.errorString());
        }
        return false;
    }
    if (!stage_files(in, staging.path(), nullptr, error_out)) {
        return false;
    }

    IsoWriteOptions options;
    options.volume_id = QStringLiteral("LSW_PAYLOAD");
    if (!write_iso_from_tree(staging.path(), in.output_iso_path, options, std::nullopt,
                             error_out)) {
        return false;
    }
    LSW_INFO("payload ISO built at {} ({} bytes via libisofs)", in.output_iso_path.toStdString(),
             QFileInfo(in.output_iso_path).size());
    return true;
}

}
