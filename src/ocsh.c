    for(int i=0;i<nc;i++){
        /* Un builtin seul doit s'exécuter dans le shell parent (go/export). */
        if(nc==1 && !bg && builtin(cmds[i].argv[0])){
            int savein=dup(STDIN_FILENO), saveout=dup(STDOUT_FILENO);
            if(cmds[i].in){int fd=open(cmds[i].in,O_RDONLY);if(fd<0)perror(cmds[i].in);else{dup2(fd,0);close(fd);}}
            if(cmds[i].out){int fd=open(cmds[i].out,O_WRONLY|O_CREAT|(cmds[i].append?O_APPEND:O_TRUNC),0644);if(fd<0)perror(cmds[i].out);else{dup2(fd,1);close(fd);}}
            int r=run_builtin(&cmds[i]); fflush(stdout);
            dup2(savein,0);dup2(saveout,1);close(savein);close(saveout);
            for(int j=0;j<nc-1;j++){close(pipes[j][0]);close(pipes[j][1]);}
            return r;
        }
        pid_t pid=fork();
        if(pid<0){perror("fork");return 1;}
        if(pid==0){
            signal(SIGINT,SIG_DFL); signal(SIGCHLD,SIG_DFL);
            if(i>0)dup2(pipes[i-1][0],STDIN_FILENO);
            if(i<nc-1)dup2(pipes[i][1],STDOUT_FILENO);
            for(int j=0;j<nc-1;j++){close(pipes[j][0]);close(pipes[j][1]);}
            if(cmds[i].in){int fd=open(cmds[i].in,O_RDONLY);if(fd<0){perror(cmds[i].in);_exit(1);}dup2(fd,0);close(fd);}
            if(cmds[i].out){int fd=open(cmds[i].out,O_WRONLY|O_CREAT|(cmds[i].append?O_APPEND:O_TRUNC),0644);if(fd<0){perror(cmds[i].out);_exit(1);}dup2(fd,1);close(fd);}
            if(builtin(cmds[i].argv[0])) { int r=run_builtin(&cmds[i]); fflush(NULL); _exit(r); }
            execvp(cmds[i].argv[0],cmds[i].argv);
            fprintf(stderr,"%s: commande introuvable ou erreur d'exécution: %s\n",cmds[i].argv[0],strerror(errno));
            _exit(errno==ENOENT?127:126);
        }
        pids[i]=pid;
    }
    for(int j=0;j<nc-1;j++){close(pipes[j][0]);close(pipes[j][1]);}
    if(bg){last_bg=pids[nc-1];printf("[%ld]\n",(long)last_bg);return 0;}
    int status=0;
    for(int i=0;i<nc;i++){int st; if(waitpid(pids[i],&st,0)>=0 && i==nc-1)status=WIFEXITED(st)?WEXITSTATUS(st):128+WTERMSIG(st);}
    return status;
}

static int execute_line(const char *input) {
    char *expanded=alias_expand_line(input);
    char *tokens[MAX_ARGS*2]; int nt=tokenize(expanded,tokens,MAX_ARGS*2);
    free(expanded);
    if(!nt){free_tokens(tokens,nt);return 0;}
    Command cmds[MAX_CMDS]; int bg=0;
    int nc=parse_commands(tokens,nt,cmds,&bg);
    int result=nc<0?2:execute_pipeline(cmds,nc,bg);
    free_tokens(tokens,nt); return result;
}

static void load_rc(void) {
    const char *home=getenv("HOME"); if(!home)return;
    char path[4096]; snprintf(path,sizeof path,"%s/.ocshrc",home);
    FILE *f=fopen(path,"r"); if(!f)return;
    char *line=NULL; size_t cap=0;
    while(getline(&line,&cap,f)>0) execute_line(line);
    free(line); fclose(f);
}

static int run_script(const char *file) {
    FILE *f=fopen(file,"r"); if(!f){perror(file);return 1;}
    char *line=NULL; size_t cap=0; int result=0;
    while(getline(&line,&cap,f)>0){
        char *p=line; while(isspace((unsigned char)*p))p++;
        if(!*p || *p=='#')continue;
        result=execute_line(p);
    }
    free(line);fclose(f);return result;
}

int main(int argc,char **argv) {
    struct sigaction sa; memset(&sa,0,sizeof sa);
    sa.sa_handler=on_sigchld; sigemptyset(&sa.sa_mask); sa.sa_flags=SA_RESTART|SA_NOCLDSTOP;
    sigaction(SIGCHLD,&sa,NULL);
    signal(SIGINT,SIG_IGN);
    set_alias("list", "ls");
    set_alias("show", "cat");
    set_alias("copy", "cp");
    set_alias("move", "mv");
    set_alias("del", "rm");
    set_alias("newdir", "mkdir");
    set_alias("newfile", "touch");
    load_rc();
    if(argc>1)return run_script(argv[1]);
    char *line=NULL; size_t cap=0;
    while(1){
        if(child_changed)reap_children();
        printf("ocsh> ");fflush(stdout);
        ssize_t n=getline(&line,&cap,stdin);
        if(n<0){putchar('\n');break;}
        if(n && line[n-1]=='\n')line[n-1]='\0';
        if(!*line)continue;
        add_history(line);
        last_status=execute_line(line);
    }
    free(line);
    for(int i=0;i<history_count;i++)free(history[i]);
    return 0;
}
