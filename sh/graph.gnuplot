set encoding utf8
width = int(ARG3)
if (ARG4 eq "ansi") {
    set terminal dumb size width,25 ansi noenhanced
} else {
    set terminal dumb size width,25 mono noenhanced
}
set border 3
set tics nomirror
set grid ytics back
set key outside bottom center horizontal
if (ARG1 eq "zipf") {
    set title "Закон Ципфа: частота / ранг"
    set xlabel "Ранг слова (логарифмическая шкала)"
    unset ylabel
    set logscale xy
    set format x "10^%L"
    set format y "10^%L"
    plot ARG2 using 1:2 with lines title "Корпус" linecolor rgb "#24b9d1", \
         ARG2 using 1:3 with lines title "Закон C/r" linecolor rgb "#efa941"
} else {
    set title "Время токенизации, мс"
    set xlabel "Размер текста, КиБ"
    unset ylabel
    set xrange [0:*]
    set yrange [0:*]
    unset key
    plot ARG2 using 1:2 with points pointtype "." linecolor rgb "#24b9d1"
}
