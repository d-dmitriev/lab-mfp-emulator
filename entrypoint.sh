#!/bin/bash
set -e

mkdir -p /var/run/dbus /var/spool/cups-pdf/ANONYMOUS /etc/airsane /scan_docs
chmod 777 /var/spool/cups-pdf/ANONYMOUS
chmod 1777 /tmp /var/spool/cups/tmp
rm -f /var/run/dbus/pid /var/run/avahi-daemon/pid

# Тестовый градиентный лист A4 (150 dpi), если документ ещё не положен
if [ ! -f /scan_docs/document.pnm ]; then
  python3 -c '
w, h = 1240, 1754
with open("/scan_docs/document.pnm", "wb") as f:
    f.write(f"P6\n{w} {h}\n255\n".encode())
    for y in range(h):
        f.write(b"".join(bytes((x * 255 // w, y * 255 // h, 180)) for x in range(w)))
'
fi

# Конфигурация применяется один раз, чтобы строки не дублировались при перезапуске
if [ ! -f /etc/cups/.lab-configured ]; then
  echo "TempDir /tmp" >> /etc/cups/cups-files.conf

  sed -i 's|^#*Out .*|Out /var/spool/cups-pdf/ANONYMOUS|' /etc/cups/cups-pdf.conf
  sed -i 's|^#*AnonDirName .*|AnonDirName /var/spool/cups-pdf/ANONYMOUS|' /etc/cups/cups-pdf.conf
  sed -i 's|^#*UserUMask .*|UserUMask 0000|' /etc/cups/cups-pdf.conf

  sed -i 's/^Listen localhost:631/Listen 0.0.0.0:631/' /etc/cups/cupsd.conf
  sed -i 's/Order allow,deny/Order allow,deny\n  Allow all/g' /etc/cups/cupsd.conf
  echo "ServerAlias *" >> /etc/cups/cupsd.conf
  echo "DefaultEncryption Never" >> /etc/cups/cupsd.conf
  echo "WebInterface Yes" >> /etc/cups/cupsd.conf

  sed -i 's/^test/#test/' /etc/sane.d/dll.conf
  grep -q "^filepnm" /etc/sane.d/dll.conf || echo "filepnm" >> /etc/sane.d/dll.conf

  touch /etc/cups/.lab-configured
fi

cat << 'IGNORE' > /etc/airsane/ignore.conf
^escl:.*
^airscan:.*
IGNORE

dbus-daemon --system --fork
avahi-daemon -D

/usr/local/bin/cupsd-lab -c /etc/cups/cupsd.conf
sleep 2

lpadmin -p Lab-MFP-Class -E -v cups-pdf:/ -m lsb/usr/cups-pdf/CUPS-PDF_opt.ppd
lpadmin -p Lab-MFP-Class -o printer-is-shared=true

python3 -m http.server 8000 -d /var/spool/cups-pdf/ANONYMOUS &

exec /usr/local/bin/airsaned --listen-port=8090 --local-scanners-only=true