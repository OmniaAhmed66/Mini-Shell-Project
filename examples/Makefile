CC     = gcc
CFLAGS = -g -Wall

all: cat_grep cat_grep_output ls_output

%: %.c
	$(CC) $(CFLAGS) -o $@ $<

clean:
	rm -f cat_grep cat_grep_output ls_output
