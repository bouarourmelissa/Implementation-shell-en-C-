#include <errno.h>
#include <fcntl.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <stdbool.h>
#include <sys/wait.h>
#include <unistd.h>
#include <signal.h>

#include "shell-utils.h"

#define INPUT_BUFFER_SIZE 2048
#define MAX_TOKENS 256

int test_arriere_plan (char **tokens ,int *nb_tokens){
        if (*nb_tokens >0 && strcmp(tokens[*nb_tokens-1],"&")==0){
                tokens[*nb_tokens-1]=NULL;
                (*nb_tokens)--;
                return 1;
        }
	return 0;
}

void sigchld_handler(int sig){
    	int status;
    	pid_t pid;
    	while ((pid = waitpid(-1,&status,WNOHANG)) > 0){
        	printf("processus %d ramassé\n", pid);
    	}
}

int main(){
  	char line[INPUT_BUFFER_SIZE+ 1];
  	char *data;
  	char *tokens[MAX_TOKENS + 1];
  	int nb_tokens;
	
  	while (true){
		
    		printf("commande: ");
    		data = fgets(line, INPUT_BUFFER_SIZE, stdin);
    		if (data == NULL){
      			if (errno){
        			perror("fgets");
        			exit(1);
      			}else{
        			fprintf(stderr, "EOF: exiting\n");
        			exit(0);
      			}
    		}
    		if (strlen(data) == INPUT_BUFFER_SIZE-1){
      			fprintf(stderr, "Input line too long: exiting\n");
      			exit(1);
    		}
    		nb_tokens = split_tokens(tokens,data,MAX_TOKENS);

			int arriere_plan = test_arriere_plan(tokens, &nb_tokens);

    		if (nb_tokens == MAX_TOKENS){
      			fprintf(stderr, "Too many tokens: exiting\n");
      			exit(1);
    		}
    		if (nb_tokens <= 0){
      			fprintf(stderr, "No tokens found: exiting\n");
      			exit(1);
    		}
    		if (strcmp(tokens[0], "exit") == 0){
      			exit(0);
    		}
		bool flag = check(tokens,"|");
		/* cas de commande avec | */
		if (flag){
			char **tokens_tmp1 = tokens;
			char **tokens_tmp2 = trouve_tube(tokens_tmp1,"|");
			int fd_in = 0;
			pid_t pid;
			while (tokens_tmp2 != NULL){
    				int fd[2];
    				pipe(fd);
				pid = fork();
    				if (pid == 0){
        				close(fd[0]);
        				dup2(fd_in,0);
        				dup2(fd[1],1);
        				close(fd[1]);
        				execvp(tokens_tmp1[0],tokens_tmp1);
					fprintf(stderr,"%s: command not found\n",tokens_tmp1[0]);
        				exit(1);
   				}
				wait(NULL);
    				close(fd[1]);
    				if (fd_in != 0){
					close(fd_in);
				}
    				fd_in = fd[0];
    				tokens_tmp1 = tokens_tmp2;
    				tokens_tmp2 = trouve_tube(tokens_tmp1,"|");
			}
			char* file_in  = trouve_redirection(tokens_tmp1,"<");
			char* file_out = trouve_redirection(tokens_tmp1,">");
			pid = fork();
			if (pid== 0){
				dup2(fd_in,0);
        			if (file_in != NULL){
					int fd = open(file_in,O_RDONLY);
					if (fd<0){
						fprintf(stderr,"%s: Permission denied\n",file_in);
                				exit(1);
            				}
            				dup2(fd,0);
            				close(fd);
        			}
				if (file_out != NULL){
            				int fd = open(file_out, O_CREAT|O_WRONLY|O_TRUNC,0644);
            				if (fd<0){
                				fprintf(stderr,"%s: Permission denied\n",file_out);
                				exit(1);
            				}
            				dup2(fd,1);
            				close(fd);
        			}
    				execvp(tokens_tmp1[0],tokens_tmp1);
				fprintf(stderr,"%s: command not found\n",tokens_tmp1[0]);	
    				exit(1);
			}
			wait(NULL);
			if (fd_in != 0){
				close(fd_in);
			}
			continue;
		}
		/* cas de commande avec > */
		char* file_out = trouve_redirection(tokens,">");
		if (file_out != NULL){
      			pid_t pid = fork();
      			if (pid == 0){
            			int fd = open(file_out, O_CREAT|O_WRONLY|O_TRUNC,0644);
            			if (fd<0){
					fprintf(stderr,"%s: Permission denied\n",file_out);
              				exit(1);
            			}
          			dup2(fd,1);
            			close(fd);
        			execvp(tokens[0],tokens);
				fprintf(stderr,"%s: command not found\n",tokens[0]);	
        			exit(1);
			}
			if (!arriere_plan){
				wait (NULL);
			}else{
				printf("processus %d en arriere plan \n",pid);
			}
			continue;	
		}
		/* cas de commande avec < */
		char* file_in = trouve_redirection(tokens,"<");
		if (file_in != NULL){
			pid_t pid = fork();
			if (pid == 0){
            			int fd = open(file_in,O_RDONLY);
            			if (fd<0){
					fprintf(stderr,"%s: Permission denied\n",file_in);
              				exit(1);
            			}
            			dup2(fd,0);
            			close(fd);
        			execvp(tokens[0],tokens);
				fprintf(stderr,"%s: command not found\n",tokens[0]);	
        			exit(1);
      			}
			if (!arriere_plan){
				wait(NULL);
			}else{
				printf("processus %d en arriere plan \n",pid);
			}
			continue;
		}
		pid_t pid = fork();
		if (pid == 0){
			execvp(tokens[0],tokens);
			fprintf(stderr,"%s: command not found\n",tokens[0]);	
			exit(1);
		}
		if (! arriere_plan){
			wait(NULL);
		}else {
			printf(" processus %d en arriere plan \n ",pid);
		}
		signal (SIGCHLD,sigchld_handler);
  	}
  	return 0;
}
