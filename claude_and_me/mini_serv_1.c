#include <unistd.h>
#include <stdlib.h>
#include <stdio.h>
#include <string.h>
#include <netinet/ip.h>

int	count = 0, fdmax = 0;
int	ids[FD_SETSIZE];
char	*msgs[FD_SETSIZE];
fd_set	afds, wfds, rfds;
char	rbuff[1001], wbuff[42];

int extract_message(char **buf, char **msg)
{
	char	*newbuf;
	int	i;

	*msg = 0;
	if (*buf == 0)
		return (0);
	i = 0;
	while ((*buf)[i])
	{
		if ((*buf)[i] == '\n')
		{
			newbuf = calloc(1, sizeof(*newbuf) * (strlen(*buf + i + 1) + 1));
			if (newbuf == 0)
				return (-1);
			strcpy(newbuf, *buf + i + 1);
			*msg = *buf;
			(*msg)[i + 1] = 0;
			*buf = newbuf;
			return (1);
		}
		i++;
	}
	return (0);
}

char *str_join(char *buf, char *add)
{
	char	*newbuf;
	int		len;

	if (buf == 0)
		len = 0;
	else
		len = strlen(buf);
	newbuf = malloc(sizeof(*newbuf) * (len + strlen(add) + 1));
	if (newbuf == 0)
		return (0);
	newbuf[0] = 0;
	if (buf != 0)
		strcat(newbuf, buf);
	free(buf);
	strcat(newbuf, add);
	return (newbuf);
}

void	fatal_error(void)
{
	write (2, "Fatal error\n", 12);
	exit(1);
}

//ssize_t send(int sockfd, const void *buf, size_t len, int flags); -1
void	notify(int author, char *msg)
{
	for (int fd = 0; fd <= fdmax; fd++)
	{
		if (FD_ISSET(fd, &wfds) && fd != author)
			send(fd, msg, strlen(msg), 0);
	}
}

void	register_client(int client)
{
	if (client > fdmax)
		fdmax = client;
	ids[client] = count++;
	msgs[client] = NULL;
	FD_SET(client, &afds);
	sprintf(wbuff, "server: client %d just arrived\n", ids[client]);
	notify(client, wbuff);
}

void	disconnect_client(int client)
{
	sprintf(wbuff, "server: client %d just left\n", ids[client]);
	notify(client, wbuff);
	free(msgs[client]);
	FD_CLR(client, &afds);
	if (client == fdmax)
	{
		for (int fd = fdmax - 1; fd > 2; fd--)
		{
			if (FD_ISSET(fd, &afds))
			{
				fdmax = fd;
				break;
			}
		}
	}
	close(client);
}

void	send_message(int client)
{
	char	*msg;
	int		ret;

	while ((ret = extract_message(&msgs[client], &msg)) > 0)
	{
		sprintf(wbuff, "client %d: ", ids[client]);
		notify(client, wbuff);
		notify(client, msg);
		free(msg);
	}
	if (ret < 0)
		fatal_error();
}

//int socket(int domain, int type, int protocol); On error, -1 
//void FD_SET(int fd, fd_set *set);
int		create_socket(void)
{
	fdmax = socket(AF_INET, SOCK_STREAM, 0);
	if (fdmax < 0)
		fatal_error();
	FD_SET(fdmax, &afds);
	return fdmax;
}

//void bzero(void *s, size_t n);
// int bind(int sockfd, const struct sockaddr *addr, socklen_t addrlen); -1
// int listen(int sockfd, int backlog); -1
//int accept(int sockfd, struct sockaddr *addr, socklen_t *addrlen);
//int select(int nfds, fd_set *readfds, fd_set *writefds, fd_set *exceptfds, struct timeval *timeout);-1
//ssize_t recv(int sockfd, void *buf, size_t len, int flags); 0 -1
int		main(int ac, char *av[])
{
	int					sockfd;
	struct sockaddr_in	servaddr;

	if (ac != 2)
	{
		write(2, "Wrong number of arguments\n", 26);
		exit(1);
	}
	FD_ZERO(&afds);
	sockfd = create_socket();
	bzero(&servaddr, sizeof(servaddr));
	servaddr.sin_family = AF_INET;
	servaddr.sin_port = htons(atoi(av[1]));
	servaddr.sin_addr.s_addr = htonl(0x7F000001);

	if (bind(sockfd, (const struct sockaddr*)&servaddr, sizeof(servaddr)) < 0)
		fatal_error();
	if (listen(sockfd, SOMAXCONN) < 0)
		fatal_error();

	while (1)
	{
		rfds = wfds = afds;

		if (select(fdmax + 1, &rfds, &wfds, NULL, NULL) < 0)
			fatal_error();
		for (int fd = 0; fd <= fdmax; fd++)
		{
			if (!FD_ISSET(fd, &rfds))
				continue;
			if (fd == sockfd)
			{
				int client = accept(fd, NULL, NULL);
				if (client > 0)
				{
					register_client(client);
					break ;
				}
			}
			else
			{
				int bytes = recv(fd, rbuff, 1000, 0);
				if (bytes <= 0)
				{
					disconnect_client(fd);
					break ;
				}
				rbuff[bytes] = '\0';
				msgs[fd] = str_join(msgs[fd], rbuff);
				if (!msgs[fd])
					fatal_error();
				send_message(fd);
			}
		}
	}


	return 0;
}

//           struct sockaddr_in {
//               sa_family_t    sin_family; /* address family: AF_INET */
//               in_port_t      sin_port;   /* port in network byte order */
//               struct in_addr sin_addr;   /* internet address */
//           };

