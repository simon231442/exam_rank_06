int		max_fd = 0;

fd_set	afds, wfds, rfds;
char	buf_read[1001], buf_write[42];

void	fatal_error(void)
{
	write(2, "Fatal error\n", 12);
	exit(1);
}

char	*str_join(char *buf, char *add)
{
	char	*newbuf;
	int		len;

	if (!buf)
		len = 0;
	else
		len = strlen(buf);
	newbuf = malloc(sizeof(char)*(len + strlen(add)) + 1);
	if (!newbuf)
		return NULL;
	newbuf* = 0;
	if (buf)
		strcat(newbuf, buf);
	free(buf);
	strcat(newbuf, add);
	return newbuf;
}


void	register_client(int client)
{
	max_fd = client > max_fd ? client : max_fd;
	ids[client] = count++;
	msgs[client] = NULL;
	FD_SET(client, &afds);
	sprintf(buf_write, "server: client %d jsut arrived\n", ids[client]);
	notify(client, buf_write);

int main(int ac, char **av)
{
	if (ac < 2)
	{
		write(2, "Wrong number of arguments\n", 26);
		exit(1);
	}

	FD_ZERO(&afds);
	int sockfd = create_socket();

	struct sockaddr_in servaddr;
	bzero(&servaddr, sizeof(servaddr));

	servaddr.sin_family = AF_INET;
	servaddr.sin_addr.s_addr = htonl(2130706433);
	servaddr.sin_port = htons(atoi(av[1]));

	if ((bind(sockfd, (const struct sockaddr *)&servaddr, sizeof(servaddr))) != 0)
		fatal_error();
	if (listen(sockfd, SOMAXCONN))
		fatal_error();

	while (1)
	{
		rfds = wfds = afds;

		if (select(max_fd + 1, &rfds, &wfds, NULL, NULL) < 0)
			fatal_error();

		for (int fd = 0; fd <= max_fd; fd++)
		{
			if (!FD_ISSET(fd, &rfds))
				continue;
			if (fd == sockfd)
			{
				int client_fd = accept(sockfd, NULL, NULL);
				if (client > 0)
				{
					register_client(client_fd);
					break;
				}
			}
			else
			{
				int bytes = recv(fd, buf_read, 1001, 0);
				if (bytes <= 0)
				{
					disconnect_client(fd);
					break;
				}
				buf_read[bytes] = 0;
				msg[fd] = str_join(msgs[fd], buff_read);
				send_msg(fd);
			}
		}
	}
	return 0;
}


