# SD-only controller settings for the native DTB; other variants keep MMC0 disabled.
enable_megi_sd() {
    local dtb=$1 node=/soc/mmc@1c0f000 prop
    fdtput -t s "$dtb" "$node" status okay
    fdtput -t u "$dtb" "$node" max-frequency 12500000
    fdtput -t u "$dtb" /regulator-mmc0 startup-delay-us 20000
    for prop in no-1-8-v disable-wp no-mmc no-sdio; do
        fdtput "$dtb" "$node" "$prop"
    done
    check_megi_sd "$dtb"
}

check_megi_sd() {
    local dtb=$1 node=/soc/mmc@1c0f000 prop
    test "$(fdtget -t s "$dtb" "$node" status)" = okay
    test "$(fdtget -t u "$dtb" "$node" bus-width)" = 4
    test "$(fdtget -t u "$dtb" "$node" max-frequency)" = 12500000
    test "$(fdtget -t u "$dtb" /regulator-mmc0 startup-delay-us)" = 20000
    for prop in cd-gpios vmmc-supply no-1-8-v disable-wp no-mmc no-sdio; do
        fdtget "$dtb" "$node" "$prop" >/dev/null
    done
}
