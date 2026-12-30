static size_t gif(unsigned char *out, unsigned side, unsigned frames, unsigned first) {
    static const unsigned char head[] = {0x81, 0, 0, 255, 0, 0, 0, 255, 0, 0, 0, 255, 255, 255, 255};
    size_t n = 0;
    memcpy(out, "GIF89a", 6);
    out[6] = out[8] = (unsigned char)side;
    out[7] = out[9] = 0;
    memcpy(out + 10, head, sizeof(head));
    n = 10 + sizeof(head);
    for (unsigned f = 0; f < frames; ++f) {
        const unsigned char control[] = {0x21, 0xf9, 4, 0, 10, 0, 0, 0, 0x2c, 0, 0, 0, 0, (unsigned char)side,
            0, (unsigned char)side, 0, 0, 2};
        memcpy(out + n, control, sizeof(control));
        n += sizeof(control);
        unsigned char bits[255] = {0};
        unsigned at = 0;
        for (unsigned i = 0; i < side * side * 2 + 1; ++i) {
            const unsigned code = i == side * side * 2 ? 5 : i % 2 ? (first + f) % 3 : 4;
            for (unsigned b = 0; b < 3; ++b, ++at)
                if (code >> b & 1) bits[at / 8] |= (unsigned char)(1 << at % 8);
        }
        const unsigned size = (at + 7) / 8;
        out[n++] = (unsigned char)size;
        memcpy(out + n, bits, size);
        n += size;
        out[n++] = 0;
    }
    out[n++] = 0x3b;
    return n;
}

static int shown(Vivid *ui, const char *key) {
    const VividId id = vv_lookup(ui, vivid_key(key));
    const VvPicture *p = id ? vv_picture(ui, ui->nodes[id].desc.image) : NULL;
    if (!p) return -1;
    const uint8_t *pixel = p->slot >= VV_FIRST_IMAGE ? ui->hub->textures[p->slot].pixels : p->pixels;
    return pixel[0] > 200 ? 0 : pixel[1] > 200 ? 1 : pixel[2] > 200 ? 2 : -1;
}

static bool ready(Vivid *ui) {
    vivid_frame(ui, 420, 1500, 1, now);
    for (unsigned i = 0; i < 20000 && ui->loading; ++i) {
        vv_sleep(1);
        vivid_poll(ui, now);
        if (vivid_changed(ui)) vivid_frame(ui, 420, 1500, 1, now);
    }
    return !ui->loading;
}

static void check_pictures(Vivid *ui, State *s) {
    static unsigned char film[2000], other[2000], junk[64] = "GIF89a and nothing else that makes sense";
    s->data = film;
    s->bytes = gif(film, 6, 3, 0);
    frame(ui);
    CHECK(rect_of(ui, "instead").w < 0);
    CHECK(ready(ui));
    NEAR(rect_of(ui, "drawing").w, 200); NEAR(rect_of(ui, "drawing").h, 100);
    NEAR(rect_of(ui, "wide").h, 30); NEAR(rect_of(ui, "round").h, 40);
    CHECK(rect_of(ui, "instead").w > 0 && rect_of(ui, "missing").w == 80 && rect_of(ui, "nothing").w > 0);
    NEAR(rect_of(ui, "film").w, 6);
    CHECK(shown(ui, "film") == 0 && shown(ui, "still") == 0 && !vivid_changed(ui) &&
        vivid_deadline(ui) < now + 0.11);
    for (int i = 1; i < 7; ++i) {
        now += 0.09;
        frame(ui);
        CHECK(shown(ui, "film") == i % 3 && shown(ui, "still") == 0);
    }
    now += 100;
    frame(ui);
    frame(ui);
    CHECK(vivid_deadline(ui) > now && vivid_deadline(ui) < now + 0.11);
    s->away = true;
    settle(ui);
    CHECK(!vivid_changed(ui) && !isfinite(vivid_deadline(ui)));
    s->away = false;
    frame(ui);
    CHECK(isfinite(vivid_deadline(ui)));
    ui->hub->reduced_motion = true;
    settle(ui);
    CHECK(!isfinite(vivid_deadline(ui)) && shown(ui, "film") == 0);
    ui->hub->reduced_motion = false;
    s->data = other;
    s->bytes = gif(other, 10, 2, 1);
    CHECK(ready(ui));
    NEAR(rect_of(ui, "film").w, 10);
    CHECK(shown(ui, "film") == 1 && shown(ui, "still") == 1);
    s->data = junk;
    s->bytes = sizeof(junk);
    CHECK(ready(ui) && idle(ui) && shown(ui, "film") == -1 && rect_of(ui, "film").w > 0);
    for (size_t n = 0; n < 60; ++n) {
        VvSource source[2] = {{.ticket = vv_parcel_send(film, n)}};
        CHECK(source->ticket);
        vv_picture_free(vv_picture_load(source));
        CHECK(!vv_parcel_take(source->ticket));
    }
}
