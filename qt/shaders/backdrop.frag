// Unlit and outside the tonemapping, like Studio.backdrop with
// applyPostProcessToneMap: false.
VARYING vec2 texcoord;

void MAIN()
{
    FRAGCOLOR = vec4(texture(picture, vec2(texcoord.x, 1.0 - texcoord.y)).rgb, 1.0);
}
