#!/bin/bash
# The whole tour, one script after the other (they share the machine: not in parallel).
# usage: TOUR_AE_DATA=<dir> TOUR_AO_DATA=<dir> run_tour.sh      (the editor must be built: build-ui/Source/Tools/editor/relive-editor)
cd "$(dirname "$0")"
for s in t_rest.py t_ae.py t_door.py t_ao2.py t_level.py t_links.py t_fg.py t_zoom.py; do python3 $s ae || exit 1; done
