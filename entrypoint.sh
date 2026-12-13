#!/bin/bash
set -e

mkdir -p /var/run/dbus /var/spool/cups-pdf/ANONYMOUS /etc/airsane /scan_docs
chmod 777 /var/spool/cups-pdf/ANONYMOUS
chmod 1777 /tmp /var/spool/cups/tmp
echo "TempDir /tmp" >> /etc/cups/cups-files.conf
rm -f /var/run/dbus/pid /var/run/avahi-daemon/pid

# Если файл документа для сканера ещё не положен — создаём тестовый градиентный лист
if [ ! -f /scan_docs/document.pnm ]; then
  python3 -c '
w, h = 600, 800
header = f"P6\n{w} {h}\n255\n".encode()
data = bytearray()
for y in range(h):
    for x in range(w):
        data.extend((x * 255 // w, y * 255 // h, 180))
open("/scan_docs/document.pnm", "wb").write(header + data)
'
fi

# Настройка cups-pdf: сохранять все PDF от любых клиентов в ANONYMOUS
sed -i 's|^#*Out .*|Out /var/spool/cups-pdf/ANONYMOUS|' /etc/cups/cups-pdf.conf
sed -i 's|^#*AnonDirName .*|AnonDirName /var/spool/cups-pdf/ANONYMOUS|' /etc/cups/cups-pdf.conf
sed -i 's|^#*UserUMask .*|UserUMask 0000|' /etc/cups/cups-pdf.conf

# Открытая конфигурация CUPS
sed -i 's/^Listen localhost:631/Listen 0.0.0.0:631/' /etc/cups/cupsd.conf
sed -i 's/Order allow,deny/Order allow,deny\n  Allow all/g' /etc/cups/cupsd.conf
echo "ServerAlias *" >> /etc/cups/cupsd.conf
echo "DefaultEncryption Never" >> /etc/cups/cupsd.conf

# Подключение самописного SANE-драйвера filepnm
sed -i 's/^test/#test/' /etc/sane.d/dll.conf
grep -q "^filepnm" /etc/sane.d/dll.conf || echo "filepnm" >> /etc/sane.d/dll.conf

cat << 'IGNORE' > /etc/airsane/ignore.conf
^escl:.*
^airscan:.*
IGNORE

# Запуск D-Bus, mDNS (Avahi) и принт-сервера CUPS
dbus-daemon --system --fork
avahi-daemon -D

/usr/local/bin/cupsd-lab -c /etc/cups/cupsd.conf
sleep 2

lpadmin -p Lab-MFP-Class -E -v cups-pdf:/ -m lsb/usr/cups-pdf/CUPS-PDF_opt.ppd
lpadmin -p Lab-MFP-Class -o printer-is-shared=true

# Веб-сервер для просмотра распечатанных PDF-файлов (порт 8000)
python3 -m http.server 8000 -d /var/spool/cups-pdf/ANONYMOUS &

# Запуск эмулятора сетевого сканера (порт 8090)
exec /usr/local/bin/airsaned --listen-port=8090 --local-scanners-only=true