FROM debian:bookworm-slim

ENV DEBIAN_FRONTEND=noninteractive

# Установка CUPS, PDF-драйвера, Avahi, Python и инструментов сборки
RUN apt-get update && apt-get install -y \
    cups \
    printer-driver-cups-pdf \
    avahi-daemon \
    dbus \
    sane-utils \
    libsane-dev \
    build-essential \
    cmake \
    libjpeg-dev \
    libpng-dev \
    libavahi-client-dev \
    libusb-1.0-0-dev \
    python3 \
    git \
    && rm -rf /var/lib/apt/lists/*

# Сборка AirSane из официального репозитория
RUN git clone https://github.com/SimulPiscator/AirSane.git /tmp/AirSane \
    && mkdir /tmp/AirSane/build && cd /tmp/AirSane/build \
    && cmake .. && make -j$(nproc) && make install \
    && rm -rf /tmp/AirSane

COPY filepnm.c /tmp/filepnm.c

RUN LIBDIR=$(find /usr/lib -name "sane" -type d | head -n 1) \
    && gcc -shared -fPIC \
    -Dsane_init=sane_filepnm_init \
    -Dsane_exit=sane_filepnm_exit \
    -Dsane_get_devices=sane_filepnm_get_devices \
    -Dsane_open=sane_filepnm_open \
    -Dsane_close=sane_filepnm_close \
    -Dsane_get_option_descriptor=sane_filepnm_get_option_descriptor \
    -Dsane_control_option=sane_filepnm_control_option \
    -Dsane_get_parameters=sane_filepnm_get_parameters \
    -Dsane_start=sane_filepnm_start \
    -Dsane_read=sane_filepnm_read \
    -Dsane_cancel=sane_filepnm_cancel \
    -Dsane_set_io_mode=sane_filepnm_set_io_mode \
    -Dsane_get_select_fd=sane_filepnm_get_select_fd \
    /tmp/filepnm.c -o "$LIBDIR/libsane-filepnm.so.1" \
    && ln -sf "$LIBDIR/libsane-filepnm.so.1" "$LIBDIR/libsane-filepnm.so" \
    && rm -f /tmp/filepnm.c

# Разрешаем Avahi работать без systemd и копируем cupsd для обхода AppArmor хоста
RUN sed -i 's/rlimit-nproc=3/#rlimit-nproc=3/' /etc/avahi/avahi-daemon.conf \
    && cp /usr/sbin/cupsd /usr/local/bin/cupsd-lab

COPY entrypoint.sh /entrypoint.sh
RUN chmod +x /entrypoint.sh

EXPOSE 631 8000 8090 5353/udp

CMD ["/entrypoint.sh"]