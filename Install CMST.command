#!/bin/zsh -f
emulate -R zsh
export LC_ALL=en_US.UTF-8
umask 077
root=${0:A:h}
app="$root/build/cmst"
bin="$HOME/.local/bin"
dest="$bin/transtart"
marker="$bin/.transtart-cmst"
here=0
targetLabel='~/.local/bin/transtart'
if [[ $# == 1 && $1 == --here ]]; then
  here=1
  bin=$PWD
  dest="$bin/cmst"
  marker="$bin/.cmst-install"
  targetLabel='./cmst  (current folder)'
elif (( $# )); then
  print -u2 'Unexpected arguments'
  exit 2
fi
unset CMST_COPY_ONLY
shellName=${SHELL:t}
fishExe=$SHELL
case $shellName in
  fish|zsh|bash) ;;
  *) shellName=manual ;;
esac
wideAsset="$root/installer/wide.txt"
largeAsset="$root/installer/radio.txt"
smallAsset="$root/installer/compact.txt"
[[ -x $app && -f $wideAsset && -f $largeAsset && -f $smallAsset ]] || {
  print -u2 'Extract the whole package or build CMST first.'
  exit 1
}
version=$("$app" version 2>/dev/null) || { print -u2 'Cannot run CMST on this Mac.'; exit 1; }
wide=("${(@f)$(<"$wideAsset")}")
full=("${(@f)$(<"$largeAsset")}")
small=("${(@f)$(<"$smallAsset")}")
arch=$(uname -m)
digest() {
  local hash
  hash=$(/usr/bin/shasum -a 256 < "$1") || return 1
  print -r -- "${hash%% *}"
}
managed() {
  [[ -f $marker && -O $marker && ! -L $marker && -f $dest && -O $dest && ! -L $dest ]] || return 1
  if ((here)); then
    local hash
    hash=$(digest "$dest") || return 1
    [[ $(<"$marker") == "CMST-v1 $hash" ]] || return 1
  fi
  return 0
}
installHere() {
  local tmp hash
  local fresh=0
  if [[ -e $dest || -L $dest || -e $marker || -L $marker ]]; then
    managed || return 1
  else
    fresh=1
  fi
  tmp=$(mktemp -d "$bin/.cmst-stage.XXXXXXXX") || return 1
  {
    cp "$app" "$tmp/cmst" && chmod 755 "$tmp/cmst" && cmp -s "$app" "$tmp/cmst" || return 1
    hash=$(digest "$tmp/cmst") || return 1
    print -r -- "CMST-v1 $hash" > "$tmp/receipt" || return 1
    if ((fresh)); then
      ln "$tmp/receipt" "$marker" || return 1
      if ! ln "$tmp/cmst" "$dest"; then
        [[ $marker -ef "$tmp/receipt" ]] && rm -f "$marker"
        return 1
      fi
    else
      managed || return 1
      ln "$dest" "$tmp/previous" || return 1
      mv -f "$tmp/cmst" "$dest" || return 1
      if ! mv -f "$tmp/receipt" "$marker"; then
        mv -f "$tmp/previous" "$dest"
        return 1
      fi
    fi
    verifyApp
  } always {
    rm -rf "$tmp"
  }
}
installApp() {
  if ((here)); then installHere; return $?; fi
  [[ ! -L $marker && ! -L $dest && ! -L $bin ]] || return 1
  [[ ! -e $dest ]] || managed || return 1
  case $shellName in
    fish) "$fishExe" --no-config -c 'source "$argv[1]"' "$root/install-transtart.fish" || return 1 ;;
    zsh) /bin/zsh -f "$root/install-transtart.command" || return 1 ;;
    *)
      CMST_COPY_ONLY=1 /bin/zsh -f "$root/install-transtart.command" || return 1
      if [[ $shellName == bash ]]; then
        local profile="$HOME/.bash_profile" file
        for file in .bash_profile .bash_login .profile; do
          if [[ -f "$HOME/$file" ]]; then profile="$HOME/$file"; break; fi
        done
        local entry='case ":$PATH:" in *":$HOME/.local/bin:"*) ;; *) export PATH="$HOME/.local/bin:$PATH" ;; esac # CMST transtart'
        grep -Fqx -- "$entry" "$profile" 2>/dev/null || printf '\n%s\n' "$entry" >> "$profile" || return 1
      fi ;;
  esac
  verifyApp
}
verifyApp() {
  managed && cmp -s "$app" "$dest" && [[ $("$dest" version) == "$version" ]]
}
removeApp() {
  managed && cmp -s "$app" "$dest" && rm -f "$dest" "$marker"
}
[[ -t 0 && -t 1 ]] || { print -u2 'Open this installer in Terminal.'; exit 1; }
esc=$'\e['
reset="${esc}0;40m"
grey="${esc}38;5;245m"
yellow="${esc}38;5;227m"
cyan="${esc}38;5;81m"
white="${esc}97m"
green="${esc}38;5;114m"
red="${esc}38;5;210m"
blue="${esc}48;5;25;97;1m"
at() { frame+="${esc}${1};${2}H${3}${4}${reset}"; }
box() {
  local -i y=$1 x=$2 h=$3 w=$4 j
  local label=" $5 " edge=$6
  local rule=${(l:$((w-2))::─:)}
  at $y $x "$edge" "┌$rule┐"
  at $y $((x+2)) "$edge" "$label"
  for ((j=y+1;j<y+h-1;j++)); do
    at $j $x "$edge" '│'
    at $j $((x+w-1)) "$edge" '│'
  done
  at $((y+h-1)) $x "$edge" "└$rule┘"
}
choice=1
message='Ready. Your recordings and settings stay in place.'
if ((here)); then
  message="Destination: ${(q)dest}"
fi
tone=$grey
confirm=0
draw() {
  local -i w=$((COLUMNS>116?116:COLUMNS)) h=$((LINES>39?39:LINES))
  local -i left=$((w*39/100)) i x y
  ((left<29)) && left=29
  if ((h>=${#wide}+8 && w>=100 && w-left<70)); then left=$((w-70)); fi
  local frame="${reset}${esc}2J" state='Not installed' action=Install
  if ((w<66 || h<24)); then
    at 1 1 "$yellow" 'Resize to 66 × 24 or larger. Q quits.'
    print -rn -- "$frame"
    return
  fi
  if managed; then
    state=Installed
    action=Update
    if cmp -s "$dest" "$app"; then state='Up to date'; action=Reinstall; fi
  elif [[ -e $dest || -L $dest ]]; then state='Name occupied'; fi
  local -a items art
  items=("$action CMST" 'Verify installation' 'Repair installation' 'Launch CMST' 'Uninstall CMST')
  local title='CMST  /  Installer'
  at 1 2 "$red" "● ${yellow}● ${green}●"
  at 1 $(((w-${#title})/2+1)) "$white" "$title"
  local badge="v${version#CMST }"
  at 1 $((w-${#badge}-1)) "$cyan" "$badge"
  box 3 1 5 $left Status "$grey"
  at 4 3 "$green" "◆ $state"
  at 5 3 "$white" "macOS  /  $arch  /  $shellName"
  at 6 3 "$cyan" "$targetLabel"
  box 8 1 7 $left Actions "$yellow"
  for i in {1..5}; do
    local row=" $i  $items[i]"
    local color=$white
    ((i==5)) && color=$red
    ((choice==i)) && color=$blue
    at $((8+i)) 2 "$color" "${(r:$((left-2)):: :)row}"
  done
  box 15 1 $((h-18)) $left Details "$grey"
  local -a a b
  a=('Copy the app and set up' 'Compare the installed' 'Replace the app and' 'Open the installed' 'Remove the command.')
  b=('the shell command.' 'app with this release.' 'refresh shell access.' 'terminal dashboard.' 'Keep data and PATH.')
  if ((here)); then
    a[1]='Copy cmst directly to'
    b[1]='the current folder.'
    a[3]='Restore this local copy.'
    b[3]='Keep shell settings.'
    a[5]='Remove ./cmst.'
  fi
  at 16 3 "$white" "$a[choice]"
  at 17 3 "$white" "$b[choice]"
  at 19 3 "$cyan" 'User account only'
  ((h>=26)) && at 20 3 "$grey" 'No administrator needed'
  ((h>=29)) && at 22 3 "$grey" 'Wi-Fi access is optional.'
  box 3 $((left+1)) $((h-6)) $((w-left)) 'CM Signal Transmitter' "$grey"
  local -i width=33
  art=("${small[@]}")
  if ((w-left>=70 && h>=${#wide}+8)); then
    art=("${wide[@]}"); width=68
  elif ((w-left>=46 && h>=${#full}+8)); then
    art=("${full[@]}"); width=44
  fi
  x=$((left+1+(w-left-width)/2))
  y=$((3+(h-6-${#art})/2))
  for ((i=1;i<=${#art};i++)); do
    ((y+i-1<=3 || y+i-1>=h-4)) && continue
    at $((y+i-1)) $x "${esc}38;5;$((i*3<=${#art}?159:i*3<=2*${#art}?81:75))m" "$art[i]"
  done
  box $((h-3)) 1 3 $w 'Command log' "$grey"
  at $((h-2)) 3 "$tone" "${message[1,$((w-4))]}"
  at $h 2 "$yellow" "↑↓ ${white}Move   ${yellow}1–5 ${white}Select   ${yellow}Enter ${white}Run   ${yellow}Q ${white}Quit"
  print -rn -- "$frame"
}
restore() { print -rn -- $'\e[0m\e[?25h\e[?1049l'; }
trap restore EXIT
trap 'exit 130' INT TERM HUP
print -rn -- $'\e[?1049h\e[?25l'
trap 'draw' WINCH
while true; do
  draw
  read -rsk1 key || break
  if [[ $key == $'\e' ]]; then
    read -rsk1 -t 0.1 part && [[ $part == '[' ]] && read -rsk1 -t 0.1 part && key="arrow$part"
  fi
  [[ $key == [qQ] ]] && break
  ((COLUMNS>=66 && LINES>=24)) || continue
  if ((confirm)); then
    confirm=0
    if [[ $key != [yY] ]]; then message='Cancelled.'; tone=$grey; continue; fi
    key=$'\n'
  elif [[ $key == $'\n' || $key == $'\r' ]] && ((choice==5)); then
    confirm=1; message='Remove transtart and keep data?  Y confirm / N cancel'
    ((here)) && message='Remove ./cmst and keep data?  Y confirm / N cancel'
    tone=$red; continue
  fi
  case $key in
    arrowA|k) choice=$(((choice+3)%5+1));;
    arrowB|j) choice=$((choice%5+1));;
    [1-5]) choice=$key;;
    $'\n'|$'\r')
      tone=$green
      case $choice in
        1|3)
          message='Installing and verifying CMST…'; tone=$yellow; draw
          if installApp >/dev/null 2>&1; then
            tone=$green; message='Installed. Open a new terminal and run transtart.'; choice=4
            if ((here)); then message='Installed. Run ./cmst in this folder.'
            elif [[ $shellName == manual ]]; then message='Installed. Add ~/.local/bin to your shell PATH.'; fi
          else tone=$red; message='Setup failed. Check permissions and command ownership.'; fi ;;
        2) if verifyApp; then message='Verified. Installed binary matches this release.'
           else tone=$red; message='Missing or different binary. Install this release first.'; fi ;;
        4) if verifyApp; then restore; trap - EXIT WINCH INT TERM HUP; exec "$dest"
           else tone=$red; message='Install this release before launching.'; fi ;;
        5) if removeApp; then
             message='Removed transtart. Data and PATH preserved.'
             ((here)) && message='Removed ./cmst. Data and launcher preserved.'
             choice=1
           else tone=$red; message='No matching managed installation. Nothing removed.'; fi ;;
      esac ;;
  esac
done
