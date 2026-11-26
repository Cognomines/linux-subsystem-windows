#include "lsw/host/vm/domain_importer.hpp"

#include "lsw/base/log.hpp"
#include "lsw/host/config/settings.hpp"
#include "lsw/host/config/vm_state.hpp"
#include "lsw/host/vm/domain_handle.hpp"
#include "lsw/host/vm/libvirt_connection.hpp"

#include <QFileInfo>
#include <QRegularExpression>
#include <QString>
#include <QUuid>

#include <cstdlib>
#include <libvirt/libvirt.h>

namespace lsw::host::vm {

bool DomainImporter::import_existing(LibvirtConnection& conn, const config::Settings& settings,
                                     config::VmState& vms) {
    if (!conn.is_open()) {
        return false;
    }
    auto* d = ::virDomainLookupByName(conn.raw(), config::kVmName);
    if (d == nullptr) {
        return false;
    }
    DomainHandle handle{d};

    config::VmRecord rec;
    rec.name = config::kVmName;
    unsigned char uuid_bytes[VIR_UUID_BUFLEN] = {};
    if (::virDomainGetUUID(d, uuid_bytes) == 0) {
        rec.uuid = QUuid::fromRfc4122(
            QByteArray(reinterpret_cast<const char*>(uuid_bytes), VIR_UUID_BUFLEN));
    } else {
        rec.uuid = QUuid::createUuid();
    }
    rec.disk_path = settings.vm_disk_path();
    rec.nvram_path = settings.vm_nvram_path();
    rec.payload_iso_path = settings.vm_payload_iso_path();
    rec.install_media_path = settings.vm_install_media_path();
    if (char* xml_raw = ::virDomainGetXMLDesc(d, VIR_DOMAIN_XML_INACTIVE)) {
        const QString xml = QString::fromUtf8(xml_raw);
        rec.first_boot_done = xml.contains(QStringLiteral("max_outputs=1"));
        // Preserve existing disk path if the domain already points to one.
        const auto disk_match = QRegularExpression(QStringLiteral("<source[^>]*file='([^']+\\.qcow2)'[^>]*/>"))
                                    .match(xml);
        if (disk_match.hasMatch()) {
            const QString existing = disk_match.captured(1);
            if (QFileInfo::exists(existing))
                rec.disk_path = existing;
        }
        if (xml.contains(QStringLiteral("bus='virtio'")) && xml.contains(QStringLiteral("dev='vda'"))) {
            rec.disk_bus = QStringLiteral("virtio-blk");
        } else if (xml.contains(QStringLiteral("bus='nvme'"))) {
            rec.disk_bus = QStringLiteral("nvme");
        }
        const auto nvram_match = QRegularExpression(QStringLiteral("<nvram[^>]*>([^<]+\\.fd)</nvram>"))
                                     .match(xml);
        if (nvram_match.hasMatch()) {
            const QString existing = nvram_match.captured(1);
            if (QFileInfo::exists(existing))
                rec.nvram_path = existing;
        }
        ::free(xml_raw);
    }
    vms.add(std::move(rec));
    LSW_INFO("found existing libvirt domain '{}', registered with manager", config::kVmName);
    return true;
}

}
