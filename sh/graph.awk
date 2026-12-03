function value(name, text, at, part) {
    at=index(text, "\"" name "\"")
    if (!at) return ""
    part=substr(text,at+length(name)+2)
    sub(/^[[:space:]]*:[[:space:]]*/,"",part)
    if (!match(part,/^-?[0-9]+([.][0-9]+)?([eE][+-]?[0-9]+)?/)) return ""
    return substr(part,RSTART,RLENGTH)+0
}
function log10(number) { return log(number)/log(10) }
function mark(x,y,symbol, column,row,position) {
    column=int((x-xmin)/(xmax-xmin)*(width-1)+0.5)
    row=int((ymax-y)/(ymax-ymin)*(height-1)+0.5)
    if (column<0 || column>=width || row<0 || row>=height) return
    position=row SUBSEP column
    if (kind=="time" && (position in grid)) grid[position]="#"
    else if (!(position in grid) || grid[position]==symbol) grid[position]=symbol
    else grid[position]="#"
}
BEGIN {
    RS="}"
    width=columns>0 ? columns-16 : 56
    if (width<20) width=20
    if (width>64) width=64
    height=15
}
kind=="zipf" && /"rank"/ {
    rank=value("rank",$0); frequency=value("freq",$0); expected=value("zipf",$0)
    if (rank=="" || frequency=="" || expected=="" || rank<1 || frequency<=0 || expected<=0) {invalid=1; next}
    count++; x[count]=log10(rank); y[count]=log10(frequency); z[count]=log10(expected)
    if (count==1 || x[count]>xmax) xmax=x[count]
    if (count==1 || y[count]>ymax) ymax=y[count]
    if (z[count]>ymax) ymax=z[count]
    if (count==1 || y[count]<ymin) ymin=y[count]
    if (z[count]<ymin) ymin=z[count]
}
kind=="time" && /"bytes"[[:space:]]*:/ && /"ms"[[:space:]]*:/ {
    bytes=value("bytes",$0); milliseconds=value("ms",$0)
    if (bytes=="" || milliseconds=="" || bytes<0 || milliseconds<0) {invalid=1; next}
    count++; x[count]=bytes/1024; y[count]=milliseconds
    if (x[count]>xmax) xmax=x[count]
    if (y[count]>ymax) ymax=y[count]
}
END {
    if (invalid || !count || (kind!="zipf" && kind!="time")) {
        print "Ошибка: нет корректных измерений для графика." > "/dev/stderr"
        exit 1
    }
    xmin=0
    if (kind=="zipf") { ymin=int(ymin)-1; ymax=int(ymax)+1 }
    else ymin=0
    if (xmax<=xmin) xmax=xmin+1
    if (ymax<=ymin) ymax=ymin+1
    for (i=1;i<=count;i++) {
        mark(x[i],y[i],"*")
        if (kind=="zipf") mark(x[i],z[i],".")
    }
    if (kind=="zipf") print "\n  Закон Ципфа: log10(частоты) / log10(ранга)"
    else print "\n  Время токенизации (мс) / размер текста (КиБ)"
    for (row=0;row<height;row++) {
        level=ymax-(ymax-ymin)*row/(height-1)
        if (row==0 || row==height-1 || row%4==0) printf "  %7.2f |",level
        else printf "          |"
        for (column=0;column<width;column++) printf "%s", ((row SUBSEP column) in grid ? grid[row,column] : " ")
        print ""
    }
    printf "          +"
    for (column=0;column<width;column++) printf "-"
    printf "\n           0%*s%.2f\n",width-7,"",xmax
    printf "  Точек измерения: %d\n",count
    if (kind=="zipf") print "  * корпус   . C/r   # совпавшие точки; обе оси логарифмические."
    else print "  * документ; # несколько измерений в одной ячейке."
}
