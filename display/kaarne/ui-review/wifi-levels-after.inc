        bool mono=c->colors[KU_LINE].pixel==c->colors[KU_PAPER].pixel;
        if(mono&&bars<1)glyph_mask(c,r,GLYPH_wifi0_outline,KU_INK);
        else glyph_mask(c,r,GLYPH_wifi0,bars>=1?KU_ACTION:KU_LINE);
        if(mono&&bars<2)glyph_mask(c,r,GLYPH_wifi1_outline,KU_INK);
        else glyph_mask(c,r,GLYPH_wifi1,bars>=2?KU_ACTION:KU_LINE);
        if(mono&&bars<3)glyph_mask(c,r,GLYPH_wifi2_outline,KU_INK);
        else glyph_mask(c,r,GLYPH_wifi2,bars>=3?KU_ACTION:KU_LINE);
        if(mono&&bars<4)glyph_mask(c,r,GLYPH_wifi3_outline,KU_INK);
        else glyph_mask(c,r,GLYPH_wifi3,bars>=4?KU_ACTION:KU_LINE);
