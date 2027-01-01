objdump -d -M intel --start-address=0x864680 --stop-address=0x864cc0 /g/USM.exe | tail -n +8 | cut -f1,3 | grep -v int3 | tr '\n' ';'
echo; objdump -d -M intel /g/USM.exe | cut -f1,3 > /tmp/a; echo REG; grep -n "0x977154" /tmp/a | cut -c1-120
