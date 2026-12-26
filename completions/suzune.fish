# fish completion for suzune
function __suzune_presets
    suzune presets 2>/dev/null | string sub -s 3 | string replace -r '  \[built-in\].*$' ''
end
function __suzune_sinks
    echo auto
    suzune devices 2>/dev/null | string match -r '\S+$'
end

set -l cmds --headless --verbose status on off config compare devices presets load next prev undo redo save delete rename describe import export backup restore preamp band tone output quit help
complete -c suzune -f
complete -c suzune -n "not __fish_seen_subcommand_from $cmds" -l headless -d 'Run the equalizer without a window'
complete -c suzune -n "not __fish_seen_subcommand_from $cmds" -l verbose -d 'Also print what Suzune is doing'
complete -c suzune -n "not __fish_seen_subcommand_from $cmds" -a status -d 'Show output device, preset and filters'
complete -c suzune -n "not __fish_seen_subcommand_from $cmds" -a on -d 'Enable the equalizer'
complete -c suzune -n "not __fish_seen_subcommand_from $cmds" -a off -d 'Disable the equalizer'
complete -c suzune -n "not __fish_seen_subcommand_from $cmds" -a config -d 'List, show or change settings'
complete -c suzune -n "__fish_seen_subcommand_from config; and test (count (commandline -opc)) -eq 2" -a "loudness crossfeed balance softclip autostart tray visualizer visualizer-style mode font theme accent language"
complete -c suzune -n "__fish_seen_subcommand_from config; and __fish_seen_subcommand_from crossfeed softclip autostart tray visualizer; and test (count (commandline -opc)) -eq 3" -a "on off"
complete -c suzune -n "__fish_seen_subcommand_from config; and __fish_seen_subcommand_from visualizer-style; and test (count (commandline -opc)) -eq 3" -a "bars peaks mirror dots line wave"
complete -c suzune -n "__fish_seen_subcommand_from config; and __fish_seen_subcommand_from language; and test (count (commandline -opc)) -eq 3" -a "system en id ja zh_CN zh_HK zh_TW"
complete -c suzune -n "__fish_seen_subcommand_from config; and __fish_seen_subcommand_from loudness; and test (count (commandline -opc)) -eq 3" -a "off subtle normal strong"
complete -c suzune -n "__fish_seen_subcommand_from config; and __fish_seen_subcommand_from mode; and test (count (commandline -opc)) -eq 3" -a "simple advanced"
complete -c suzune -n "__fish_seen_subcommand_from config; and __fish_seen_subcommand_from font; and test (count (commandline -opc)) -eq 3" -a "roboto system"
complete -c suzune -n "__fish_seen_subcommand_from config; and __fish_seen_subcommand_from theme; and test (count (commandline -opc)) -eq 3" -a "dark light system desktop"
complete -c suzune -n "not __fish_seen_subcommand_from $cmds" -a compare -d 'Switch between the original and the equalizer'
complete -c suzune -n "__fish_seen_subcommand_from compare; and test (count (commandline -opc)) -eq 2" -a "on off"
complete -c suzune -n "not __fish_seen_subcommand_from $cmds" -a describe -d 'Describe a user preset'
complete -c suzune -n "not __fish_seen_subcommand_from $cmds" -a devices -d 'List detected outputs'
complete -c suzune -n "not __fish_seen_subcommand_from $cmds" -a presets -d 'List presets'
complete -c suzune -n "not __fish_seen_subcommand_from $cmds" -a load -d 'Load a preset'
complete -c suzune -n "not __fish_seen_subcommand_from $cmds" -a next -d 'Next preset (pinned ones if any)'
complete -c suzune -n "not __fish_seen_subcommand_from $cmds" -a prev -d 'Previous preset'
complete -c suzune -n "not __fish_seen_subcommand_from $cmds" -a undo -d 'Undo the last change'
complete -c suzune -n "not __fish_seen_subcommand_from $cmds" -a redo -d 'Redo the last undone change'
complete -c suzune -n "not __fish_seen_subcommand_from $cmds" -a save -d 'Save the current filters as a preset'
complete -c suzune -n "not __fish_seen_subcommand_from $cmds" -a delete -d 'Delete a user preset'
complete -c suzune -n "not __fish_seen_subcommand_from $cmds" -a rename -d 'Rename a user preset'
complete -c suzune -n "not __fish_seen_subcommand_from $cmds" -a import -d 'Import an EQ file (.txt, .irs, .wav)'
complete -c suzune -n "not __fish_seen_subcommand_from $cmds" -a export -d 'Export the current filters'
complete -c suzune -n "not __fish_seen_subcommand_from $cmds" -a backup -d 'Save all settings and your presets in one file'
complete -c suzune -n "not __fish_seen_subcommand_from $cmds" -a restore -d 'Bring back settings and presets from a backup'
complete -c suzune -n "not __fish_seen_subcommand_from $cmds" -a preamp -d 'Set the preamp (dB)'
complete -c suzune -n "not __fish_seen_subcommand_from $cmds" -a band -d 'Add, change or remove a band'
complete -c suzune -n "not __fish_seen_subcommand_from $cmds" -a tone -d 'Show or set a tone control'
complete -c suzune -n "not __fish_seen_subcommand_from $cmds" -a output -d 'Show, or pin the EQ to one output'
complete -c suzune -n "not __fish_seen_subcommand_from $cmds" -a quit -d 'Stop a running instance'
complete -c suzune -n "not __fish_seen_subcommand_from $cmds" -a help -d 'Show help'

complete -c suzune -n "__fish_seen_subcommand_from load delete rename save describe; and test (count (commandline -opc)) -eq 2" -a "(__suzune_presets)"
complete -c suzune -n "__fish_seen_subcommand_from import export backup restore; and test (count (commandline -opc)) -eq 2" -F
complete -c suzune -n "__fish_seen_subcommand_from output; and test (count (commandline -opc)) -eq 2" -a "(__suzune_sinks)"
complete -c suzune -n "__fish_seen_subcommand_from tone; and test (count (commandline -opc)) -eq 2" -a "bass_gain bass_freq bass_q treble_gain treble_freq treble_q tilt auto_preamp"
complete -c suzune -n "__fish_seen_subcommand_from auto_preamp; and test (count (commandline -opc)) -eq 3" -a "on off"
complete -c suzune -n "__fish_seen_subcommand_from band; and test (count (commandline -opc)) -eq 2" -a "add set remove"
complete -c suzune -n "__fish_seen_subcommand_from add; and test (count (commandline -opc)) -eq 3" -a "PK LSC HSC"
complete -c suzune -n "__fish_seen_subcommand_from set; and test (count (commandline -opc)) -ge 4" -a "type= freq= gain= q="
