{ pkgs ? import <nixpkgs> { } }:

pkgs.mkShell {
  packages = with pkgs; [
    meson
    ninja
    pkg-config
  ];

  buildInputs = with pkgs; [
    json-glib
    libpulseaudio
    gtk4
    gtk4-layer-shell
  ];
}