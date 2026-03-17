path /bin:/usr/bin
alias list = 'echo file1 file2 file3'
alias upper = 'tr a-z A-Z'
list | upper
alias | upper
path | upper
which echo | upper
echo "Testing builtin in pipeline"
echo "line1" | wc -l
alias search = 'grep test'
echo "test line" | search
echo test | echo success
alias search = 'grep file'
list | search
unalias upper
list | upper
history
