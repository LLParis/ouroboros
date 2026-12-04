# Checks of the built programs. Prints one PASS or FAIL line per check.
status=0

formats=$(../build/kv_tool formats 2>&1)
if [ "$formats" = "csv json" ]; then
    echo "PASS tool_offers_every_exporter"
else
    echo "FAIL tool_offers_every_exporter: got '$formats'"
    status=1
fi

limit=$(../build/kv_tool limit 2>&1)
if [ $? -eq 0 ] && [ "$limit" = "12" ]; then
    echo "PASS tool_uses_the_build_limit"
else
    echo "FAIL tool_uses_the_build_limit: got '$limit'"
    status=1
fi

demo=$(../build/kv_tool demo csv 2>&1)
if [ "$demo" = "$(cat expected_csv.txt)" ]; then
    echo "PASS tool_writes_csv"
else
    echo "FAIL tool_writes_csv: got '$demo'"
    status=1
fi

sleep 1
sed -i 's/#define KV_VERSION "1.4"/#define KV_VERSION "9.9"/' ../include/base.hpp
make -C .. build > out/rebuild.log 2>&1
version=$(../build/kv_tool version 2>&1)
if [ "$version" = "kv 9.9 (base 9.9)" ] && ../build/test_kv > /dev/null 2>&1; then
    echo "PASS header_change_reaches_every_program"
else
    echo "FAIL header_change_reaches_every_program: got '$version'"
    status=1
fi

exit $status
