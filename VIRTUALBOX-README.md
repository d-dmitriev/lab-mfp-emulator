## Шаг 1. Подготовка виртуальной машины (VirtualBox + Ubuntu)

1. Установите Git и Docker (если ещё не установлены):

```bash
sudo apt update
sudo apt install -y git curl util-linux-extra
curl -fsSL https://get.docker.com | sudo sh
sudo usermod -aG docker $USER
newgrp docker
```

2. Узнайте параметры вашей локальной сети внутри ВМ (имя интерфейса, подсеть и шлюз):

```bash
ip -brief addr
ip route | grep default
```

Запомните три значения, например:
- Имя интерфейса (HOST_IFACE): enp0s3 (или enp0s9, eth0)
- Подсеть (LAN_SUBNET): 192.168.50.0/24
- Шлюз (LAN_GATEWAY): 192.168.50.1
- Свободный IP для МФУ (MFP_IP): например, 192.168.50.200

## Шаг 2. Клонирование и настройка сети

1. Склонируйте репозиторий и перейдите в директорию проекта:

```bash
git clone https://github.com/d-dmitriev/network-mfp-stand.git mfp-emulator
cd mfp-emulator
mkdir -p scan_docs printed_pdfs
```

2. Создайте файл .env из шаблона и впишите параметры вашей сети из Шага 1:

```bash
cp .env.example .env
nano .env
```

Содержимое .env:

```text
HOST_IFACE=enp0s9
LAN_SUBNET=192.168.50.0/24
LAN_GATEWAY=192.168.50.1
MFP_IP=192.168.50.200
```

Настройка неразборчивого режима для внутренней сети:

```bash
sudo ip link set enp0s9 promisc on

sudo tee /etc/systemd/system/promisc-enp0s9.service > /dev/null << 'EOF'
[Unit]
Description=Enable promiscuous mode on enp0s9
After=network-online.target
Wants=network-online.target

[Service]
Type=oneshot
ExecStart=/sbin/ip link set enp0s9 promisc on
RemainAfterExit=yes

[Install]
WantedBy=multi-user.target
EOF

sudo systemctl enable --now promisc-enp0s9.service
```

## Шаг 3. Сборка и запуск контейнера

1. Запустите сборку образа и старт контейнера в фоновом режиме:

```bash
docker compose up -d --build
```

2. Проверьте, что внутри контейнера успешно поднялись сканер и принтер:

```bash
docker exec lab-mfp scanimage -L
docker exec lab-mfp lpstat -p
```

Ожидаемый вывод:
- device 'filepnm:0' is a Lab-MFP Document-Scanner flatbed scanner
- printer Lab-MFP-Class is idle.

## Шаг 4. Подключение и проверка с клиента (Windows / macOS)

> Важно: из-за особенностей работы драйвера macvlan в ядре Linux обращаться к IP-адресу контейнера (192.168.1.250) нужно с другой машины в сети — например, с хостового ПК или с параллельно запущенной ВМ Windows (её сеть также должна быть в режиме Сетевой мост / Bridged Adapter).

1. Автопоиск в Windows 10/11:

- Откройте Параметры → Bluetooth и устройства → Принтеры и сканеры → Добавить устройство.
- Через 5–10 секунд в списке появятся Lab-MFP-Class и Lab-MFP Document-Scanner — добавьте оба устройства.

2. Веб-интерфейсы стенда:

- Распечатанные PDF-файлы: http://192.168.50.200:8000
- Веб-интерфейс сканера (AirSane): http://192.168.50.200:8090
- Веб-интерфейс принт-сервера (CUPS): http://192.168.50.200:631

## Дополнительно: замена документа в сканере

По умолчанию при первом запуске контейнер генерирует тестовый градиентный лист /scan_docs/document.pnm. Чтобы сканер отдавал ваше изображение (JPG, PNG или первую страницу PDF), сконвертируйте его в формат PNM (P6 RGB):

### Способ 1. Через Python-скрипт из репозитория

```bash
sudo apt install -y python3-pil
python3 convert_to_pnm.py input.jpg
```

### Способ 2. Через ImageMagick

```bash
sudo apt install -y imagemagick

# Из JPG или PNG:
convert input.jpg scan_docs/document.pnm.tmp && mv scan_docs/document.pnm.tmp scan_docs/document.pnm

# Из первой страницы PDF (150 DPI):
convert -density 150 input.pdf[0] -alpha remove scan_docs/document.pnm.tmp && mv scan_docs/document.pnm.tmp scan_docs/document.pnm
```
