// Black soft spots. RealityKit blends them in linear light; Qt Quick 3D
// blends in sRGB, so the opacity is changed to darken the floor as much.
VARYING vec2 texcoord;

void MAIN()
{
    float a = texture(spots, vec2(texcoord.x, 1.0 - texcoord.y)).a;
    FRAGCOLOR = vec4(0.0, 0.0, 0.0, 1.0 - pow(1.0 - a, 1.0 / 2.2));
}
