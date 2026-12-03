set encoding utf8
width = int(ARG3)
if (strlen(ARG5) > 0) {
    set terminal pngcairo size 1500,950 enhanced font "Arial,16" background rgb "white"
    set output ARG5
} else { if (ARG4 eq "ansi") {
    set terminal dumb size width,25 ansi noenhanced
} else {
    set terminal dumb size width,25 mono noenhanced
} }
set border 3
set tmargin 3
set tics nomirror
set grid ytics back
set key outside bottom center horizontal spacing 1.3
set style line 1 linecolor rgb "#1679ba" linewidth 2.5
set style line 2 linecolor rgb "#e87824" linewidth 2.5 dashtype 2
if (ARG1 eq "zipf") {
    set title "Закон Ципфа: частота / ранг"
    set xlabel "Ранг слова (логарифмическая шкала)"
    unset ylabel
    set logscale xy
    set format x "10^%L"
    set format y "10^%L"
    plot ARG2 using 1:2 with lines title "Корпус" linestyle 1, \
         ARG2 using 1:3 with lines title "Закон C/r" linestyle 2
} else {
    set title "Время токенизации, мс"
    set xlabel "Размер текста, КиБ"
    unset ylabel
    set xrange [0:*]
    set yrange [0:*]
    unset key
    if (strlen(ARG5) > 0) {
        plot ARG2 using 1:2 with points linecolor rgb "#1679ba" pointtype 7 pointsize 0.35
    } else {
        plot ARG2 using 1:2 with points linecolor rgb "#1679ba" pointtype "."
    }
}
