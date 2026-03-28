#!/usr/bin/env bash
# Usage: vramdisk.sh <command> [args]
#   init | ls | write <name> <file> | read <name> | wipe <name>

BINARY="./vrd_cli"   # compiled from a thin main.c wrapper

case "$1" in
  init)
    $BINARY init
    ;;
  ls)
    $BINARY ls | awk 'NR==1{print; next} NR==2{print; next}
                      {printf "%-40s  %8s  %s\n", $1, $2, $3}'
    ;;
  write)
    [[ -z "$2" || -z "$3" ]] && echo "Usage: vramdisk.sh write <name> <file>" && exit 1
    SIZE=$(stat -c%s "$3" 2>/dev/null || stat -f%z "$3")
    echo "Writing '$3' ($SIZE bytes) as '$2'..."
    $BINARY write "$2" "$3"
    ;;
  read)
    [[ -z "$2" ]] && echo "Usage: vramdisk.sh read <name>" && exit 1
    $BINARY read "$2"
    ;;
  wipe)
    [[ -z "$2" ]] && echo "Usage: vramdisk.sh wipe <name>" && exit 1
    read -rp "Wipe '$2'? This cannot be undone. [y/N] " confirm
    [[ "$confirm" =~ ^[Yy]$ ]] && $BINARY wipe "$2" && echo "Wiped."
    ;;
  *)
    echo "Commands: init | ls | write <name> <file> | read <name> | wipe <name>"
    ;;
esac
