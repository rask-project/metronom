cmake_minimum_required(VERSION 3.19...3.24)

list(APPEND ICONS_SRC
    metronom/index.theme
    metronom/svg/half-note.svg
    metronom/svg/dotted-quarter-note.svg
    metronom/svg/quarter-note.svg
    metronom/svg/eighth-note.svg
    metronom/svg/sixteenth-note.svg
    metronom/svg/thirty-second-note.svg
    metronom/svg/dotted-eighth-note.svg
    metronom/svg/duplet.svg
    metronom/svg/triplet.svg
    metronom/svg/quartuplet.svg
    metronom/svg/quintuplet.svg
    metronom/svg/sextuplet.svg
    metronom/svg/pause.svg
    metronom/svg/play.svg
    metronom/svg/arrow-down-double.svg
    metronom/svg/arrow-up-double.svg
    metronom/svg/settings.svg
    metronom/svg/help.svg
    metronom/svg/rhythm.svg
    metronom/svg/tap.svg
)

qt_add_resources(${TARGET_NAME} "icons"
    PREFIX "/icons"
    FILES ${ICONS_SRC}
)
