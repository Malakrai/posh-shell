cd /tmp
pwd
path /bin:/usr/bin
alias ll = 'echo item1 item2 item3'
alias count_lines = 'wc -l'
alias show_files = 'echo file1.txt file2.txt'
ll | count_lines
cd /tmp
show_files
echo "file1.txt file2.txt" | count_lines
which show_files
cd /tmp
alias show_path = path
show_path
show_path | tr ':' '\n'
alias cd_home = 'cd ~'
which cd
which cd_home
echo "Current directory:"
pwd
echo "line1\nline2\nline3" | count_lines
cd /tmp
pwd
alias list_dirs = 'echo dir1 dir2 dir3'
list_dirs | count_lines
history 15
unalias show_files
which show_files
alias
exit
