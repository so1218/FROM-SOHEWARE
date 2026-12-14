struct LinePSInput
{
    float4 position : SV_POSITION;
    float4 color : COLOR; 
};

float4 main(LinePSInput input) : SV_Target
{
    return input.color;
}