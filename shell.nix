let
    nixpkgs = fetchTarball "https://github.com/NixOS/nixpkgs/tarball/nixos-26.11";
    pkgs = import nixpkgs { };

in
   pkgs.mkShell {
        buildInputs = with pkgs; [
            renode
           
        ];
   }