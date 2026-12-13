# Виртуальное сетевое МФУ в Docker

## Шаг 1. Подготовка виртуальной машины (VirtualBox + Ubuntu)

### Установка Git и Docker

Выполните на ВМ с Ubuntu (если инструменты ещё не установлены):

```bash
sudo apt update
sudo apt install -y git curl util-linux-extra
curl -fsSL https://get.docker.com | sudo sh
sudo usermod -aG docker $USER
newgrp docker
```

### Выбор схемы сети (выберите один из двух вариантов)

#### Вариант А: ВМ + хостовая Windows (через физический роутер / Сетевой мост)

Подходит, если клиент — ваш основной ПК с Windows, а роутер раздаёт адреса в локальной сети (например, 192.168.1.0/24).
1. В настройках ВМ Ubuntu откройте Сеть → Адаптер 1 и выберите Сетевой мост (Bridged Adapter) → ваш активный сетевой интерфейс.
2. Раскройте Дополнительно и переключите Неразборчивый режим (Promiscuous Mode) в положение Разрешить всё (Allow All).
3. Узнайте внутри Ubuntu имя интерфейса, подсеть и шлюз роутера:

```bash
ip -brief addr
ip route | grep default
```

> Пример значений: интерфейс enp0s8, подсеть 192.168.1.0/24, шлюз 192.168.1.1, свободный IP для МФУ — 192.168.1.250.

#### Вариант Б: Две виртуальные машины (Ubuntu + Windows) во внутренней сети (без роутера)

Подходит для полностью изолированного стенда внутри VirtualBox, когда выход в интернет и связь между ВМ разделены на два адаптера.

1. Настройка ВМ Ubuntu (сервер МФУ):

- Адаптер 1: NAT (для скачивания пакетов и сборки Docker-образа).
- Адаптер 2: Внутренняя сеть (Internal Network) с именем intnet, в разделе Дополнительно включите Неразборчивый режим: Разрешить всё (Allow All).
- Назначьте статический IP-адрес второму интерфейсу внутри Ubuntu (обычно enp0s9, проверьте через ip -brief addr), без шлюза и DNS:

```bash
sudo ip addr add 192.168.50.10/24 dev enp0s9
sudo ip link set enp0s9 up
```

(Чтобы настройка сохранялась после перезагрузки, пропишите статический адрес 192.168.50.10/24 для этого интерфейса в /etc/netplan/*.yaml без указания routes и nameservers).

Так же настройку можно выполнить через графический интерфейс пользователя:

![network-ubuntu.png](network-ubuntu.png)

2. Настройка ВМ Windows (клиент):
- Адаптер 1: Внутренняя сеть (Internal Network) с тем же именем intnet (режим Allow All).
- В свойствах сетевого адаптера Windows (IPv4) задайте статический адрес:
  - IP-адрес: 192.168.50.20
  - Маска подсети: 255.255.255.0
  - Основной шлюз и DNS: оставить пустыми.

![network-windows.png](network-windows.png)

## Шаг 2. Клонирование и настройка проекта

### Склонируйте репозиторий и перейдите в рабочую директорию:

```bash
git clone https://github.com/d-dmitriev/lab-mfp-emulator.git mfp-emulator
cd mfp-emulator
mkdir -p scan_docs printed_pdfs
```

### Создайте файл .env из шаблона и впишите параметры вашей сети из Шага 1:

```bash
cp .env.example .env
nano .env
```

- Пример .env для Варианта А (Сетевой мост / роутер):

```env
HOST_IFACE=enp0s8
LAN_SUBNET=192.168.1.0/24
LAN_GATEWAY=192.168.1.1
MFP_IP=192.168.1.250
```

- Пример .env для Варианта Б (Внутренняя сеть intnet между двумя ВМ):

```env
HOST_IFACE=enp0s9
LAN_SUBNET=192.168.50.0/24
LAN_GATEWAY=192.168.50.1
MFP_IP=192.168.50.200
```

### Для варианта Б включите неразборчивый режим (promisc) на сетевом интерфейсе ВМ Ubuntu (подставьте своё имя интерфейса вместо enp0s9):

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

### Запустите сборку образа и старт контейнера в фоновом режиме:

```bash
docker compose up -d --build
```

### Проверьте, что внутри контейнера успешно поднялись сканер и принтер:

```bash
docker exec lab-mfp scanimage -L
docker exec lab-mfp lpstat -p
```

> Ожидаемый вывод:
> - device 'filepnm:0' is a Lab-MFP Document-Scanner flatbed scanner
> - printer Lab-MFP-Class is idle.

## Шаг 4. Подключение и проверка с клиента (Windows / macOS)

> Важно: из-за особенностей работы драйвера macvlan в ядре Linux сама хостовая ВМ Ubuntu не видит IP-адрес контейнера. Подключаться нужно с клиентской машины Windows (хоста в Варианте А или второй ВМ в Варианте Б).

### Автопоиск в Windows 10/11:

- Откройте Параметры → Bluetooth и устройства → Принтеры и сканеры → Добавить устройство.
- Через 5–10 секунд в списке появятся Lab-MFP-Class и Lab-MFP Document-Scanner — добавьте оба устройства.

### Веб-интерфейсы стенда (подставьте ваш MFP_IP — 192.168.1.250 для Варианта А или 192.168.50.200 для Варианта Б):

- Распечатанные PDF-файлы: http://<MFP_IP>:8000
- Веб-интерфейс сканера (AirSane): http://<MFP_IP>:8090
- Веб-интерфейс принт-сервера (CUPS): http://<MFP_IP>:631

## Дополнительно: замена документа в сканере

По умолчанию при первом запуске контейнер генерирует тестовый градиентный лист /scan_docs/document.pnm. Чтобы сканер отдавал ваше изображение (JPG, PNG или первую страницу PDF), сконвертируйте его в формат PNM (P6 RGB):

### Способ 1. Через Python-скрипт из репозитория

```bash
sudo apt install -y python3-pil
python3 convert_to_pnm.py input.jpg
```

### Способ 2. Через ImageMagick

```bash
sudo apt install -y imagemagick poppler-utils

# Из JPG или PNG:
convert input.jpg -depth 8 ppm:scan_docs/document.pnm.tmp \
  && mv scan_docs/document.pnm.tmp scan_docs/document.pnm

# Из первой страницы PDF (150 DPI):
pdftoppm -r 150 -f 1 -l 1 -singlefile -ppm input.pdf scan_docs/document.tmp \
  && mv scan_docs/document.tmp.ppm scan_docs/document.pnm
```
