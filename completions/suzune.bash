# bash completion for suzune
_suzune_presets() { suzune presets 2>/dev/null | sed -e 's/^..//' -e 's/  \[built-in\].*$//'; }
_suzune_sinks() { suzune devices 2>/dev/null | awk '{print $NF}'; }

_suzune() {
    local cur=${COMP_WORDS[COMP_CWORD]} prev=${COMP_WORDS[1]}
    local IFS=$'\n'
    if (( COMP_CWORD == 1 )); then
        COMPREPLY=($(compgen -W $'--headless\n--verbose\nstatus\non\noff\nconfig\ncompare\ndevices\npresets\nload\nnext\nprev\nundo\nredo\nsave\ndelete\nrename\ndescribe\nimport\nexport\nbackup\nrestore\npreamp\nband\ntone\noutput\nquit\nhelp' -- "$cur"))
        return
    fi
    case $prev in
        load|delete|rename|save|describe)
            (( COMP_CWORD == 2 )) || return
            # preset names may hold spaces: quote what we offer
            local p; COMPREPLY=()
            for p in $(_suzune_presets); do
                [[ $p == "$cur"* ]] && COMPREPLY+=("$(printf '%q' "$p")")
            done ;;
        compare) (( COMP_CWORD == 2 )) && COMPREPLY=($(compgen -W $'on\noff' -- "$cur")) ;;
        config)
            if (( COMP_CWORD == 2 )); then
                COMPREPLY=($(compgen -W $'loudness\ncrossfeed\nbalance\nsoftclip\nautostart\ntray\nvisualizer\nvisualizer-style\nmode\nfont\ntheme\naccent\nlanguage' -- "$cur"))
            elif (( COMP_CWORD == 3 )); then
                case ${COMP_WORDS[2]} in
                    loudness) COMPREPLY=($(compgen -W $'off\nsubtle\nnormal\nstrong' -- "$cur")) ;;
                    crossfeed|softclip|autostart|tray|visualizer) COMPREPLY=($(compgen -W $'on\noff' -- "$cur")) ;;
                    language) COMPREPLY=($(compgen -W $'system\nen\nid\nja\nzh_CN\nzh_HK\nzh_TW' -- "$cur")) ;;
                    visualizer-style) COMPREPLY=($(compgen -W $'bars\npeaks\nmirror\ndots\nline\nwave' -- "$cur")) ;;
                    mode) COMPREPLY=($(compgen -W $'simple\nadvanced' -- "$cur")) ;;
                    font) COMPREPLY=($(compgen -W $'roboto\nsystem' -- "$cur")) ;;
                    theme) COMPREPLY=($(compgen -W $'dark\nlight\nsystem\ndesktop' -- "$cur")) ;;
                    accent) COMPREPLY=($(compgen -W $'system' -- "$cur")) ;;
                esac
            fi ;;
        import|export|backup|restore) (( COMP_CWORD == 2 )) && COMPREPLY=($(compgen -f -- "$cur")) ;;
        output) (( COMP_CWORD == 2 )) && COMPREPLY=($(compgen -W "auto"$'\n'"$(_suzune_sinks)" -- "$cur")) ;;
        tone)
            if (( COMP_CWORD == 2 )); then
                COMPREPLY=($(compgen -W $'bass_gain\nbass_freq\nbass_q\ntreble_gain\ntreble_freq\ntreble_q\ntilt\nauto_preamp' -- "$cur"))
            elif (( COMP_CWORD == 3 )) && [[ ${COMP_WORDS[2]} == auto_preamp ]]; then
                COMPREPLY=($(compgen -W $'on\noff' -- "$cur"))
            fi ;;
        band)
            if (( COMP_CWORD == 2 )); then COMPREPLY=($(compgen -W $'add\nset\nremove' -- "$cur"))
            elif (( COMP_CWORD == 3 )) && [[ ${COMP_WORDS[2]} == add ]]; then COMPREPLY=($(compgen -W $'PK\nLSC\nHSC' -- "$cur"))
            elif (( COMP_CWORD >= 4 )) && [[ ${COMP_WORDS[2]} == set ]]; then
                compopt -o nospace 2>/dev/null
                COMPREPLY=($(compgen -W $'type=\nfreq=\ngain=\nq=' -- "$cur"))
            fi ;;
    esac
}
complete -F _suzune suzune
