float3 encodeSRGB(float3 value){
    float3 c=saturate(value);
    return lerp(12.92*c,1.055*pow(c,1.0/2.4)-0.055,step(0.0031308,c));
}
