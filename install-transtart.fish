# Source this file in Fish to install and activate transtart immediately.
begin
    set -l root (path dirname (status filename))
    set -l bin "$HOME/.local/bin"
    env CMST_COPY_ONLY=1 /bin/zsh -f "$root/install-transtart.command"
    or return 1
    fish_add_path --universal --move --prepend "$bin"
    if not contains -- "$bin" $PATH
        fish_add_path --path --prepend "$bin"
    end
    if test (type -p transtart) != "$bin/transtart"; or functions -q transtart
        echo "Another transtart is taking precedence. Run type -a transtart to inspect it." >&2
        return 1
    end
    echo "Installed $bin/transtart. Type transtart to open CMST."
end
