# Instalar Sophira en Fedora 45 con Niri

## 1. Dependencias de compilación

```bash
sudo dnf install git gcc gcc-c++ meson ninja-build pkgconf-pkg-config \
  glib2-devel gtk4-devel gtk4-layer-shell-devel \
  json-glib-devel pulseaudio-libs-devel
```

## 2. Componentes del escritorio

```bash
sudo dnf install niri xwayland-satellite swaybg swaylock \
  NetworkManager NetworkManager-wifi bluez upower \
  pipewire pipewire-pulseaudio wireplumber brightnessctl \
  glib2 libnotify adwaita-icon-theme
```

Sophira usa WirePlumber para controlar el volumen, brightnessctl para el
brillo y UPower para la batería. El atajo Super+Alt+L usa el swaylock
estándar de Fedora.

## 3. Fuentes, símbolos y cursor

Inter es la fuente de la barra y los paneles. Kitty usa JetBrains Mono.
Starship y los iconos de Neovim también necesitan los símbolos de Nerd Fonts.

```bash
sudo dnf install rsms-inter-fonts jetbrains-mono-fonts fontconfig tar xz

fuentes="${XDG_DATA_HOME:-$HOME/.local/share}/fonts/SymbolsNerdFont"
iconos="${XDG_DATA_HOME:-$HOME/.local/share}/icons"
descarga=$(mktemp -d)
mkdir -p "$fuentes" "$iconos"

curl -fL https://github.com/ryanoasis/nerd-fonts/releases/download/v3.4.0/NerdFontsSymbolsOnly.tar.xz \
  -o "$descarga/simbolos.tar.xz" &&
  tar -xJf "$descarga/simbolos.tar.xz" -C "$fuentes" &&
  fc-cache -f "$fuentes"

curl -fL https://github.com/ful1e5/Bibata_Cursor/releases/download/v2.0.7/Bibata-Modern-Ice.tar.xz \
  -o "$descarga/cursor.tar.xz" &&
  tar -xJf "$descarga/cursor.tar.xz" -C "$iconos"
```

Para comprobar las tres fuentes:

```bash
fc-match Inter
fc-match 'JetBrains Mono'
fc-match 'Symbols Nerd Font Mono'
```

## 4. Compilar e instalar Sophira

```bash
git clone https://github.com/Assumger/Sophira.git ~/Sophira
cd ~/Sophira
meson setup compilacion --prefix=/usr/local --buildtype=release
meson compile -C compilacion
sudo meson install -C compilacion --no-rebuild
command -v sophira
```

Si ya tienes el repositorio, empieza en `cd ~/Sophira`.

## 5. Activar la configuración de Niri

```bash
cd ~/Sophira
install -D -b -m 644 integracion/niri/config.kdl ~/.config/niri/config.kdl
niri validate
```

En `~/.config/niri/config.kdl`, ajusta la ruta de `swaybg` a tu fondo
respaldado. Cierra sesión y elige Niri en la pantalla de acceso.
Niri arrancará Sophira automáticamente. Super+D abre el lanzador.

Para probar la sesión:

```bash
gapplication list-actions io.github.Assumger.Sophira
notify-send 'Sophira' 'Las notificaciones funcionan'
wpctl status
brightnessctl -c backlight info
```

## 6. Recuperar mis dotfiles cuando instale mis aplicaciones

```bash
cd ~/Sophira
install -D -b -m 644 integracion/kitty/kitty.conf ~/.config/kitty/kitty.conf
install -D -b -m 644 integracion/starship.toml ~/.config/starship.toml
install -D -b -m 644 integracion/nvim/init.lua ~/.config/nvim/init.lua
```

Después de instalar Starship y Zsh, añade esta línea una vez a `~/.zshrc`:

```zsh
eval "$(starship init zsh)"
```

Antes de abrir Neovim por primera vez, instala los tres plugins de la configuración:

```bash
plugins="${XDG_DATA_HOME:-$HOME/.local/share}/nvim/site/pack/sophira/start"
mkdir -p "$plugins"
git clone --depth 1 https://github.com/nvim-tree/nvim-tree.lua.git "$plugins/nvim-tree.lua"
git clone --depth 1 https://github.com/nvim-tree/nvim-web-devicons.git "$plugins/nvim-web-devicons"
git clone --depth 1 https://github.com/akinsho/bufferline.nvim.git "$plugins/bufferline.nvim"
```
