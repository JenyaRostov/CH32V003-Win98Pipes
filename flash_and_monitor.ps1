#wsl bash -c "make flash terminal"
wsl bash -c "script -q -c 'make flash terminal' /dev/null | ts '[%H:%M:%S.%.S]'"
