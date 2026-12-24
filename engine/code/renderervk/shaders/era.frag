#version 450

// Quadverse: Szene auf das Raster der Aera bringen, nach Entfernung abdunkeln, auf die Palette abbilden

layout(set = 0, binding = 0) uniform sampler2D scene;
layout(set = 1, binding = 0) uniform sampler2D depth;
layout(set = 2, binding = 0) uniform sampler2D lut; // 32x32x32 als 1024x32

layout(push_constant) uniform Params {
	vec2 cell;	// Groesse eines Bildpunkts der Aera
	float zNear;
	float zFar;
	float shade;	// staerkste Abdunklung, 0 = keine
	float overbright;
} p;

layout(location = 0) in vec2 frag_tex_coord;
layout(location = 0) out vec4 out_color;

void main() {
	ivec2 size = textureSize( scene, 0 );
	ivec2 at = min( ivec2( ( floor( gl_FragCoord.xy / p.cell ) + 0.5 ) * p.cell ), size - 1 );
	vec3 c = min( texelFetch( scene, at, 0 ).rgb * p.overbright, vec3( 1.0 ) );

	if ( p.shade > 0.0 ) {
		float d = texelFetch( depth, at, 0 ).r;
		if ( d > 0.0 ) { // 0 = Himmel, bleibt hell
			float dist = p.zFar * p.zNear / ( d * ( p.zFar - p.zNear ) + p.zNear );
			float light = 1.0 - p.shade * clamp( ( dist - 128.0 ) / 1152.0, 0.0, 1.0 );
			c *= ceil( light * 32.0 ) / 32.0;
		}
	}

	ivec3 i = ivec3( c * 31.0 + 0.5 );
	out_color = vec4( texelFetch( lut, ivec2( i.b * 32 + i.r, i.g ), 0 ).rgb / p.overbright, 1.0 );
}
