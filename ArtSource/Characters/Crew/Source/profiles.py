"""Centimetres for body offsets. All fit data is relative to ODYSSEY_CREW_01."""
def profile(role,hair,legs,width,blend,tint,rough,pores,iris,strands,arch,mass,shadow,features):
    return dict(role=role,hair=hair,legs=legs,width=width,blend=blend,tint=tint,rough=rough,
                pores=pores,iris=iris,strands=strands,arch=arch,mass=mass,shadow=shadow,features=features)

crew={
    2:profile('Flight Engineer','short04',4.6,1.055,.21,(.99,.94,.89),1.09,.93,(.58,.83,1.02),
              (.66,.55,.43),-.001,1.24,.32,{
        'caucasian-male-young':.25,'caucasian-male-old':.63,'african-male-old':.12,
        'head-square':.56,'chin-width-incr':.53,'chin-cleft-incr':.5,'nose-curve-convex':.43,
        'mouth-laugh-lines-in':.53,'asym-mouth-1-r':.19,'l-eye-bag-incr':.4,'r-eye-bag-incr':.35,
        'l-ear-flap-incr':.18,'r-ear-flap-incr':.15}),
    3:profile('Planetary Scientist','bob02',-5.5,.923,.11,(1,.97,.86),.92,1.13,(.83,.7,.64),
              (.115,.112,.11),.0021,.84,0,{
        'asian-female-young':.86,'caucasian-female-young':.14,'head-round':.32,
        'chin-height-decr':.24,'nose-curve-concave':.22,'chin-width-decr':.21,
        'l-cheek-bones-incr':.4,'r-cheek-bones-incr':.35,'mouth-cupidsbow-incr':.27,
        'mouth-lowerlip-volume-incr':.14,'asym-brown-1-l':.1}),
    4:profile('Systems Engineer','afro01',1.9,.965,.98,(.84,.78,.75),1.16,.95,(.82,.71,.62),
              (.24,.18,.16),.0018,1.02,0,{
        'african-female-young':.76,'african-female-old':.24,'head-diamond':.42,
        'nose-nostrils-width-incr':.21,'mouth-scale-horiz-incr':.15,'mouth-upperlip-volume-incr':.19,
        'l-cheek-bones-incr':.31,'r-cheek-bones-incr':.38,'chin-height-incr':.19,'asym-cheek-1-r':.13}),
    5:profile('Medical / Life Support','short03',-2.7,.946,.025,(1.04,.96,.94),1.05,1.04,(.56,.81,.8),
              (.63,.29,.147),.0033,.76,0,{
        'caucasian-female-young':.5,'caucasian-female-old':.42,'african-female-old':.08,'head-oval':.53,
        'chin-width-decr':.32,'nose-scale-horiz-decr':.24,'nose-curve-convex':.16,'mouth-laugh-lines-in':.39,
        'l-eye-bag-incr':.14,'r-eye-bag-incr':.13,'asym-mouth-1-r':.27,'mouth-cupidsbow-incr':.27}),
    6:profile('Mission Specialist','short04',2.8,1.02,.75,(1,.958,.87),1.02,1.12,(.83,.76,.57),
              (.12,.093,.078),-.0002,1.1,.17,{
        'asian-male-young':.44,'african-male-young':.4,'caucasian-male-young':.16,
        'head-rectangular':.15,'chin-bones-incr':.42,'chin-height-incr':.28,'nose-scale-horiz-incr':.23,
        'mouth-lowerlip-volume-incr':.18,'l-cheek-bones-incr':.46,'r-cheek-bones-incr':.39,
        'mouth-scale-horiz-incr':.21,'asym-brown-1-l':.19})
}
