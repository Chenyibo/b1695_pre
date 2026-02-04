main: client.c server.c
	gcc server.c -o server -Wall -Werror
	gcc client.c -o client -Wall -Werror

clean:
	rm -rf *.o server client test serverlog.txt clientlog.txt