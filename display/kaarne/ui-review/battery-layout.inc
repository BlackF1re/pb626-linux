/* Shared status-battery geometry, in physical pixels. No absent-bolt slot. */
static inline int ku_battery_bolt_reserve(int height){
    int width=14*height/62;
    return width>0?width:1;
}
static inline int ku_battery_status_width(int height,bool bolt){
    int battery=68*height/62;
    return (battery>0?battery:1)+(bolt?ku_battery_bolt_reserve(height):0);
}
