#version 120

uniform sampler2D u_texture;
uniform sampler2D u_mask;

varying vec2 out_mask_texture_coordinate;
varying vec2 out_texture_coordinate;
varying vec4 out_blend;
varying float out_program_flavor;

// Adds one pixel of a paletted texture. The texture contains indices into the palette, which is
// in u_mask: the colors are in its upper row, the strengths of the player color in the lower one.
void add_paletted(vec2 position, float weight, inout vec4 color, inout float strength) {
	float entry = (texture2D(u_texture, position).r * 255. + .5) / 256.;
	vec4 pixel = texture2D(u_mask, vec2(entry, .75));
	color += weight * vec4(pixel.rgb * pixel.a, pixel.a);
	strength += weight * texture2D(u_mask, vec2(entry, .25)).r;
}

// Does what GL_LINEAR does for other textures. Interpolating indices would make no sense.
vec4 paletted_color(out float strength) {
	vec2 size = out_mask_texture_coordinate;
	vec2 position = out_texture_coordinate * size - .5;
	vec2 corner = floor(position);
	vec2 part = position - corner;
	vec2 low = (corner + .5) / size;
	vec2 high = (corner + 1.5) / size;
	vec4 color = vec4(0.);
	strength = 0.;
	add_paletted(low, (1. - part.x) * (1. - part.y), color, strength);
	add_paletted(vec2(high.x, low.y), part.x * (1. - part.y), color, strength);
	add_paletted(vec2(low.x, high.y), (1. - part.x) * part.y, color, strength);
	add_paletted(high, part.x * part.y, color, strength);
	return vec4(color.rgb / max(color.a, .001), color.a);
}

void main() {
	if (out_program_flavor > 2.5) {
		float strength;
		vec4 color = paletted_color(strength);
		if (out_program_flavor > 3.5) {
			float gray = dot(vec3(0.299, 0.587, 0.114), color.rgb);
			color.rgb = mix(color.rgb, out_blend.rgb * gray, strength);
		}
		gl_FragColor = vec4(color.rgb, out_blend.a * color.a);
		return;
	}

	vec4 texture_color = texture2D(u_texture, out_texture_coordinate);

	// See http://en.wikipedia.org/wiki/YUV.
	float luminance = dot(vec3(0.299, 0.587, 0.114), texture_color.rgb);

	if (out_program_flavor == 0.) {
		gl_FragColor = vec4(texture_color.rgb, out_blend.a * texture_color.a);
	} else if (out_program_flavor == 1.) {
		gl_FragColor = vec4(vec3(luminance) * out_blend.rgb, out_blend.a * texture_color.a);
	} else {
		vec4 mask_color = texture2D(u_mask, out_mask_texture_coordinate);
		float blend_influence = mask_color.r * mask_color.a;
		gl_FragColor = vec4(
			mix(texture_color.rgb, out_blend.rgb * luminance, blend_influence),
				out_blend.a * texture_color.a);
	}
}
