#!/bin/zsh
# Source from zsh to update the current shell too, or double-click in Finder.
() {
  emulate -L zsh
  local app="${${(%):-%x}:A:h}/build/cmst"
  local bin="$HOME/.local/bin" envfile="${ZDOTDIR:-$HOME}/.zshenv"
  local rc="${ZDOTDIR:-$HOME}/.zshrc" dest="$bin/transtart"
  local marker="$bin/.transtart-cmst" temp
  local entry='case ":$PATH:" in *":$HOME/.local/bin:"*) ;; *) export PATH="$HOME/.local/bin:$PATH" ;; esac # CMST transtart'
  if [[ ! -x "$app" ]]; then
    print -u2 "Build CMST before installing: $app"
    return 1
  fi
  if [[ -L "$dest" || ( -e "$dest" && ! -f "$marker" ) ]]; then
    print -u2 "Existing command at $dest was left unchanged."
    return 1
  fi
  mkdir -p "$bin" || return 1
  temp=$(mktemp "$bin/.cmst.XXXXXXXX") || return 1
  if ! cp "$app" "$temp" || ! chmod 755 "$temp" || ! "$temp" version; then
    rm -f "$temp"
    return 1
  fi
  if ! touch "$marker" || ! mv -f "$temp" "$dest"; then
    rm -f "$temp"
    return 1
  fi
  if [[ "${CMST_COPY_ONLY:-}" == 1 ]]; then return 0; fi
  if ! grep -Fqx -- "$entry" "$envfile" 2>/dev/null; then
    printf '\n%s\n' "$entry" >> "$envfile" || return 1
  fi
  if grep -Fqx -- "alias transtart=${(q)app}" "$rc" 2>/dev/null &&
     ! grep -Fqx 'unalias transtart 2>/dev/null # CMST migration' "$rc"; then
    printf '\n%s\n' 'unalias transtart 2>/dev/null # CMST migration' >> "$rc" || return 1
  fi
  if [[ "${aliases[transtart]-}" == "$app" ]]; then unalias transtart; fi
  if (( ! ${path[(Ie)$bin]} )); then export PATH="$bin:$PATH"; fi
  rehash
  print "Installed $dest. Type transtart in Terminal."
}
