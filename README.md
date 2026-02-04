This code implements a network spell checker. The server contains some dictionary, and clients can ask the server if a certain work is spelled correctly or not. In addition, this project uses multiple worker threads to allow multiple clients to access the server simultaneously.

To run, open a linux terminal and type:
    make
Each of the server or client processes get their own terminal
To start the server: ./server
Server flags:
    -d - path to the dictionary (used for testing purposes)
    -s - scheduling type 0=fifo, 1=assigned priority
    -p - port number
    -w - number of workers 
    -c - number of cells (how many incoming words can be stored at once)
    -t - used to test specific client scripts: by default, it assumes one client can type words in forever, if this flag is 1, then each client can only type one word.

The provided client script creates several threads each sending one word to the server. Each thread is its own client, meaning it can test whether the server can handle multiple clients simultaneously.
To start the client: ./client
Client flags:
    -p port number
    -n number of threads 

Example 1 using nc localhost for the client:
bash 1: ./server -p 8000 -w 3 -c 16 
bash 2: nc localhost 8000
        *Type in any word*

Example 2 using the client script:
bash 1: ./server -p 8000 -w 3 -c 4 -t 1
bash 2: ./client -p 8000 -n 25

