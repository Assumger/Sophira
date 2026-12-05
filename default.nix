{ pkgs ? import <nixpkgs> { } }:

pkgs.stdenv.mkDerivation {
  name = "nyanix-shell-dev";

  src = pkgs.lib.fileset.toSource {
    root = ./.;
    fileset = pkgs.lib.fileset.unions [
      ./meson.build
      ./recursos.xml
      ./estilos.css
      ./src
    ];
  };

  nativeBuildInputs = with pkgs; [
    meson
    ninja
    pkg-config
    glib
    wrapGAppsHook4
  ];

  buildInputs = with pkgs; [
    json-glib
    libpulseaudio
    glib
    gtk4
    gtk4-layer-shell
  ];

  preFixup = ''
    gappsWrapperArgs+=(--prefix XDG_DATA_DIRS : "${pkgs.adwaita-icon-theme}/share")
    gappsWrapperArgs+=(--prefix PATH : ${pkgs.lib.makeBinPath [ pkgs.wireplumber pkgs.brightnessctl pkgs.libnotify ]})
  '';

  meta.mainProgram = "nyanixShell";
}
