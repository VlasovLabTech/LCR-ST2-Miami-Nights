static void osc_line(const UiView *v){
    const UiPlot *b=&v->plot;
    if(y<30){
        voltage_band(v,"SCOPE");
        volt_field(v->mode,101,63,!v->held && v->focus==1,10);
        volt_field(v->unit,173,73,!v->held && v->focus==2,14);
        return;
    }
    if(y>=143){
        memset(row,y==143?3:1,W);
        for(int i=0;i<2;i++){
            int left=i*160,hot=!v->held && v->focus==3+i;
            if(hot)slash(left+7,145,151,27,9,9);
            center(v->label[i],left+49,152,hot?0:10,2,1);
            axis_text(i && !b->axis?"AUTO":"/DIV",left+117,154,hot?0:5,CENTER);
        }
        return;
    }
    if(!b->trace){
        center(v->status,160,68,9,2,1);
        axis_text("J1",160,93,5,CENTER);
        return;
    }
    if(y>=123){
        axis_text(v->held?"T":"Vpp",9,127,5,LEFT);
        axis_text(v->field[0],93,127,10,CENTER);
        axis_text(v->held?"J1":"F",167,127,14,LEFT);
        axis_text(v->field[1],253,127,10,CENTER);
        return;
    }
    for(int k=0;k<3;k++)axis_text(b->scale[k],57,PLOT_Y-5+40*k,10,RIGHT);
    axis_text(v->status,57,51,b->watch&1?7:v->held?9:14,RIGHT);
    axis_text("J1",57,91,5,RIGHT);
    int h=y-PLOT_Y;
    if(h<0 || h>PLOT_END)return;
    for(int j=0;j<=10;j++)if(h%3==0 || !j || j==10)
        row[PLOT_X-1+j*25]=3;
    if(!(h%20))for(unsigned i=0;i<PLOT_WIDTH;i++)
        if(h==0 || h==PLOT_END || i%3==0)row[PLOT_X+i]=h==40?3:2;
    if(h==b->low)for(unsigned i=0;i<PLOT_WIDTH;i++)if(i%6<3)row[PLOT_X+i]=5;
    if(b->trigger!=PLOT_NONE && h%5<3)row[PLOT_X+b->trigger]=7;
    plot_trace(b,h);
    if(b->cursor!=PLOT_NONE)row[PLOT_X+b->cursor]=9;
}
