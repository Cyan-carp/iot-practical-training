app:
	arm-linux-gcc src/main.c -o build/app -pthread -I./include -L./lib -ljpeg
	scp build/app root@192.168.137.51:~
clean:
	rm build/*