let
    nixpkgs = fetchTarball "https://github.com/NixOS/nixpkgs/tarball/nixos-unstable";
    pkgs = import nixpkgs { };

in
   pkgs.mkShell {
        buildInputs = with pkgs; [
            renode
           
        ];
   }