#include "lsw/host/provision/install/autounattend.hpp"

#include "autounattend_template.hpp"
#include "win11_bypass_template.hpp"

namespace lsw::host::provision::install {

namespace {

QString sub(QString s, const QString& key, const QString& value) {
    return s.replace(QStringLiteral("{{%1}}").arg(key), value);
}

}

QString Autounattend::render(const AutounattendInputs& in) {
    QString out{embedded::kAutounattendTemplate};
    out = sub(out, "locale", in.locale);
    out = sub(out, "timezone", in.timezone);
    out = sub(out, "computer_name", in.computer_name);
    out = sub(out, "release", in.release);
    out = sub(out, "version", in.version);
    out = sub(out, "user_name", in.user_name);
    out = sub(out, "user_password", in.user_password);
    out = sub(out, "product_key_block",
              in.product_key.isEmpty()
                  ? QString{}
                  : QStringLiteral("\t\t\t\t<ProductKey>\n"
                                   "\t\t\t\t\t<Key>%1</Key>\n"
                                   "\t\t\t\t\t<WillShowUI>OnError</WillShowUI>\n"
                                   "\t\t\t\t</ProductKey>")
                        .arg(in.product_key));
    out = sub(out, "image_index", QString::number(in.image_index));
    out = sub(out, "install_from_path",
              in.install_from_path.isEmpty()
                  ? QString{}
                  : QStringLiteral("\t\t\t\t\t\t<Path>%1</Path>").arg(in.install_from_path));
    out = sub(out, "win11_bypass_block",
              in.win11_bypass ? QString{embedded::kWin11BypassTemplate} : QString{});
    // For virtio-blk installs, stage viostor on the payload ISO and tell WinPE
    // to load drivers from there. The payload CD is usually D: in WinPE, but we
    // probe common letters. Also add offlineServicing so the installed OS keeps
    // the boot-critical storage driver.
    QString winpe_drivers;
    QString offline_drivers;
    if (in.disk_bus == QStringLiteral("virtio-blk")) {
        winpe_drivers = QStringLiteral(
            "\t\t<component name=\"Microsoft-Windows-PnpCustomizationsWinPE\" "
            "processorArchitecture=\"amd64\" publicKeyToken=\"31bf3856ad364e35\" "
            "language=\"neutral\" versionScope=\"nonSxS\" "
            "xmlns:wcm=\"http://schemas.microsoft.com/WMIConfig/2002/State\" "
            "xmlns:xsi=\"http://www.w3.org/2001/XMLSchema-instance\">\n"
            "\t\t\t<DriverPaths>\n"
            "\t\t\t\t<PathAndCredentials wcm:action=\"add\" wcm:keyValue=\"1\">\n"
            "\t\t\t\t\t<Path>D:\\drivers\\viostor\\amd64\\w11</Path>\n"
            "\t\t\t\t</PathAndCredentials>\n"
            "\t\t\t\t<PathAndCredentials wcm:action=\"add\" wcm:keyValue=\"2\">\n"
            "\t\t\t\t\t<Path>E:\\drivers\\viostor\\amd64\\w11</Path>\n"
            "\t\t\t\t</PathAndCredentials>\n"
            "\t\t\t\t<PathAndCredentials wcm:action=\"add\" wcm:keyValue=\"3\">\n"
            "\t\t\t\t\t<Path>F:\\drivers\\viostor\\amd64\\w11</Path>\n"
            "\t\t\t\t</PathAndCredentials>\n"
            "\t\t\t</DriverPaths>\n"
            "\t\t</component>\n");
        offline_drivers = QStringLiteral(
            "\t\t<component name=\"Microsoft-Windows-PnpCustomizationsNonWinPE\" "
            "processorArchitecture=\"amd64\" publicKeyToken=\"31bf3856ad364e35\" "
            "language=\"neutral\" versionScope=\"nonSxS\" "
            "xmlns:wcm=\"http://schemas.microsoft.com/WMIConfig/2002/State\" "
            "xmlns:xsi=\"http://www.w3.org/2001/XMLSchema-instance\">\n"
            "\t\t\t<DriverPaths>\n"
            "\t\t\t\t<PathAndCredentials wcm:action=\"add\" wcm:keyValue=\"1\">\n"
            "\t\t\t\t\t<Path>D:\\drivers\\viostor\\amd64\\w11</Path>\n"
            "\t\t\t\t</PathAndCredentials>\n"
            "\t\t\t\t<PathAndCredentials wcm:action=\"add\" wcm:keyValue=\"2\">\n"
            "\t\t\t\t\t<Path>E:\\drivers\\viostor\\amd64\\w11</Path>\n"
            "\t\t\t\t</PathAndCredentials>\n"
            "\t\t\t\t<PathAndCredentials wcm:action=\"add\" wcm:keyValue=\"3\">\n"
            "\t\t\t\t\t<Path>F:\\drivers\\viostor\\amd64\\w11</Path>\n"
            "\t\t\t\t</PathAndCredentials>\n"
            "\t\t\t</DriverPaths>\n"
            "\t\t</component>\n");
    }
    out = sub(out, "winpe_driver_paths", winpe_drivers);
    out = sub(out, "offline_driver_paths", offline_drivers);
    return out;
}

}
